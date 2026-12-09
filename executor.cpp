#include "executor.h"
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <sstream>
#include <unordered_map>

using namespace std;

int Table::columnIndex(const string& col) const {
    for (size_t i = 0; i < columns.size(); i++)
        if (columns[i].name == col) return (int)i;
    return -1;
}

static string valueText(const Value& v) {
    return v.isNumber ? to_string(v.num) : v.text;
}

// checks if a row value matches the WHERE condition
static bool matches(const Value& left, const string& op, const Value& right) {
    int cmp;
    if (left.isNumber) cmp = (left.num < right.num) ? -1 : (left.num > right.num ? 1 : 0);
    else cmp = left.text.compare(right.text);

    if (op == "=")  return cmp == 0;
    if (op == "!=") return cmp != 0;
    if (op == "<")  return cmp < 0;
    if (op == ">")  return cmp > 0;
    if (op == "<=") return cmp <= 0;
    if (op == ">=") return cmp >= 0;
    return false;
}

Database::Database(const string& folder) : storage(folder) {
    tables = storage.loadAll();
    for (auto& [name, t] : tables)
        for (const string& col : storage.loadIndexes(name))
            if (t.columnIndex(col) != -1) buildIndex(t, col);
}

void Database::buildIndex(Table& t, const string& column) {
    int col = t.columnIndex(column);
    auto tree = make_shared<BPlusTree>(32);
    for (size_t r = 0; r < t.rows.size(); r++)
        tree->insert(t.rows[r][col].num, (int)r);
    t.indexes[column] = tree;
}

Table& Database::getTable(const string& name) {
    auto it = tables.find(name);
    if (it == tables.end()) throw runtime_error("Table '" + name + "' does not exist");
    return it->second;
}

string Database::execute(const Statement& st) {
    if (st.type == StmtType::CREATE) return runCreate(st);
    if (st.type == StmtType::CREATE_INDEX) return runCreateIndex(st);
    if (st.type == StmtType::INSERT) return runInsert(st);
    return runSelect(st);
}

string Database::runCreate(const Statement& st) {
    if (tables.count(st.table)) throw runtime_error("Table '" + st.table + "' already exists");

    Table t;
    t.name = st.table;
    for (const Column& c : st.columns) {
        if (t.columnIndex(c.name) != -1) throw runtime_error("Column '" + c.name + "' is repeated");
        t.columns.push_back(c);
    }
    storage.createTableFile(t);
    tables[st.table] = t;
    return "Table '" + st.table + "' created.";
}

string Database::runCreateIndex(const Statement& st) {
    Table& t = getTable(st.table);
    int col = t.columnIndex(st.indexColumn);
    if (col == -1) throw runtime_error("Column '" + st.indexColumn + "' does not exist in '" + t.name + "'");
    if (t.columns[col].type != "INT") throw runtime_error("Index only works on INT columns for now");
    if (t.indexes.count(st.indexColumn)) throw runtime_error("Column '" + st.indexColumn + "' already has an index");

    buildIndex(t, st.indexColumn);
    storage.addIndex(t.name, st.indexColumn);

    BPlusTree& tree = *t.indexes[st.indexColumn];
    return "Index created on " + t.name + "(" + st.indexColumn + "): " + to_string(t.rows.size()) +
           " rows, tree height " + to_string(tree.height());
}

string Database::runInsert(const Statement& st) {
    Table& t = getTable(st.table);

    if (st.values.size() != t.columns.size())
        throw runtime_error("Table '" + t.name + "' has " + to_string(t.columns.size()) +
                            " columns but you gave " + to_string(st.values.size()) + " values");

    for (size_t i = 0; i < st.values.size(); i++) {
        bool wantNumber = t.columns[i].type == "INT";
        if (st.values[i].isNumber != wantNumber)
            throw runtime_error("Column '" + t.columns[i].name + "' expects " + t.columns[i].type);
    }

    storage.appendRow(t, st.values);
    t.rows.push_back(st.values);

    int rowId = (int)t.rows.size() - 1;
    for (auto& [colName, tree] : t.indexes)
        tree->insert(st.values[t.columnIndex(colName)].num, rowId);
    return "1 row inserted.";
}

// One column of the result before we pick what to show.
// For a JOIN this holds columns from both tables.
struct SourceColumn {
    string table;
    Column col;
};

// finds "name" or "table.name" in the list. Gives an error if it is missing
// or if a plain name is in both tables of a JOIN.
static int findColumn(const vector<SourceColumn>& cols, const string& ref) {
    string table, name = ref;
    size_t dot = ref.find('.');
    if (dot != string::npos) {
        table = ref.substr(0, dot);
        name = ref.substr(dot + 1);
    }

    int found = -1;
    for (size_t i = 0; i < cols.size(); i++) {
        if (cols[i].col.name != name) continue;
        if (!table.empty() && cols[i].table != table) continue;
        if (found != -1) throw runtime_error("Column '" + ref + "' is in both tables, write it as table.column");
        found = (int)i;
    }
    if (found == -1) throw runtime_error("Column '" + ref + "' does not exist");
    return found;
}

string Database::runSelect(const Statement& st) {
    auto startTime = chrono::steady_clock::now();
    Table& t = getTable(st.table);

    vector<SourceColumn> cols;
    for (const Column& c : t.columns) cols.push_back({t.name, c});

    // rows we will look at. For a normal SELECT these point into the table,
    // for a JOIN we build combined rows first.
    vector<const vector<Value>*> rows;
    vector<vector<Value>> joined;
    string howText;

    // check the WHERE column (needs the JOIN columns, so done after the join below)
    auto checkWhere = [&]() {
        if (!st.hasWhere) return -1;
        int idx = findColumn(cols, st.where.column);
        bool colIsNumber = cols[idx].col.type == "INT";
        if (colIsNumber != st.where.value.isNumber)
            throw runtime_error("Can't compare " + cols[idx].col.type + " column '" +
                                st.where.column + "' with that value");
        return idx;
    };

    if (!st.hasJoin) {
        int whereIdx = checkWhere();

        // use the index if there is one on the WHERE column (!= can't use it)
        string whereCol = whereIdx == -1 ? "" : cols[whereIdx].col.name;
        if (st.hasWhere && t.indexes.count(whereCol) && st.where.op != "!=") {
            BPlusTree& tree = *t.indexes[whereCol];
            long long v = st.where.value.num;
            string op = st.where.op;
            vector<int> ids;

            if (op == "=")       ids = tree.find(v);
            else if (op == ">")  ids = tree.range(true, v, false, false, 0, false);
            else if (op == ">=") ids = tree.range(true, v, true, false, 0, false);
            else if (op == "<")  ids = tree.range(false, 0, false, true, v, false);
            else if (op == "<=") ids = tree.range(false, 0, false, true, v, true);

            for (int r : ids) rows.push_back(&t.rows[r]);
            howText = "used index on " + whereCol;
        } else {
            for (const auto& r : t.rows) rows.push_back(&r);
            howText = "full scan of " + to_string(t.rows.size()) + " rows";
        }
    } else {
        Table& other = getTable(st.joinTable);
        if (other.name == t.name) throw runtime_error("Joining a table with itself is not supported");
        for (const Column& c : other.columns) cols.push_back({other.name, c});

        int a = findColumn(cols, st.joinLeft);
        int b = findColumn(cols, st.joinRight);
        // make 'a' the column from the first table and 'b' from the second
        if (cols[a].table != t.name) swap(a, b);
        if (cols[a].table != t.name || cols[b].table != other.name)
            throw runtime_error("ON must compare a column of '" + t.name + "' with a column of '" + other.name + "'");
        if (cols[a].col.type != cols[b].col.type)
            throw runtime_error("Can't join an INT column with a TEXT column");
        int otherCol = b - (int)t.columns.size();

        // hash join: put the second table in a hash map by the join column,
        // then go through the first table once and look up matches.
        unordered_multimap<string, int> lookup;
        for (size_t r = 0; r < other.rows.size(); r++)
            lookup.insert({valueText(other.rows[r][otherCol]), (int)r});

        for (const auto& left : t.rows) {
            auto range = lookup.equal_range(valueText(left[a]));
            for (auto it = range.first; it != range.second; ++it) {
                vector<Value> row = left;
                const auto& right = other.rows[it->second];
                row.insert(row.end(), right.begin(), right.end());
                joined.push_back(row);
            }
        }
        for (const auto& r : joined) rows.push_back(&r);
        howText = "hash join of " + to_string(t.rows.size()) + " x " + to_string(other.rows.size()) + " rows";
    }

    int whereIdx = checkWhere();

    // which columns to show
    vector<int> showCols;
    vector<string> headers;
    if (st.selectCols.empty()) {
        for (size_t i = 0; i < cols.size(); i++) {
            showCols.push_back((int)i);
            headers.push_back(st.hasJoin ? cols[i].table + "." + cols[i].col.name : cols[i].col.name);
        }
    } else {
        for (const string& name : st.selectCols) {
            showCols.push_back(findColumn(cols, name));
            headers.push_back(name);
        }
    }

    // collect matching rows
    vector<vector<string>> result;
    for (const auto* row : rows) {
        if (whereIdx != -1 && !matches((*row)[whereIdx], st.where.op, st.where.value)) continue;
        vector<string> out;
        for (int c : showCols) out.push_back(valueText((*row)[c]));
        result.push_back(out);
    }
    double ms = chrono::duration<double, milli>(chrono::steady_clock::now() - startTime).count();

    // work out the width of each column so the table lines up
    vector<size_t> width;
    for (const string& h : headers) width.push_back(h.size());
    for (const auto& r : result)
        for (size_t i = 0; i < r.size(); i++)
            if (r[i].size() > width[i]) width[i] = r[i].size();

    ostringstream out;
    string line = "+";
    for (size_t w : width) line += string(w + 2, '-') + "+";

    out << line << "\n|";
    for (size_t i = 0; i < headers.size(); i++)
        out << " " << headers[i] << string(width[i] - headers[i].size(), ' ') << " |";
    out << "\n" << line << "\n";

    for (const auto& r : result) {
        out << "|";
        for (size_t i = 0; i < r.size(); i++)
            out << " " << r[i] << string(width[i] - r[i].size(), ' ') << " |";
        out << "\n";
    }
    if (!result.empty()) out << line << "\n";

    char timeText[32];
    snprintf(timeText, sizeof(timeText), "%.3f ms", ms);
    out << result.size() << (result.size() == 1 ? " row" : " rows") << " (" << howText << ", " << timeText << ")";
    return out.str();
}
