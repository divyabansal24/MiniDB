#include "executor.h"
#include <stdexcept>
#include <sstream>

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
}

Table& Database::getTable(const string& name) {
    auto it = tables.find(name);
    if (it == tables.end()) throw runtime_error("Table '" + name + "' does not exist");
    return it->second;
}

string Database::execute(const Statement& st) {
    if (st.type == StmtType::CREATE) return runCreate(st);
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
    return "1 row inserted.";
}

string Database::runSelect(const Statement& st) {
    Table& t = getTable(st.table);

    // which columns to show
    vector<int> showCols;
    if (st.selectCols.empty()) {
        for (size_t i = 0; i < t.columns.size(); i++) showCols.push_back((int)i);
    } else {
        for (const string& name : st.selectCols) {
            int idx = t.columnIndex(name);
            if (idx == -1) throw runtime_error("Column '" + name + "' does not exist in '" + t.name + "'");
            showCols.push_back(idx);
        }
    }

    // check the WHERE column
    int whereIdx = -1;
    if (st.hasWhere) {
        whereIdx = t.columnIndex(st.where.column);
        if (whereIdx == -1) throw runtime_error("Column '" + st.where.column + "' does not exist in '" + t.name + "'");
        bool colIsNumber = t.columns[whereIdx].type == "INT";
        if (colIsNumber != st.where.value.isNumber)
            throw runtime_error("Can't compare " + t.columns[whereIdx].type + " column '" +
                                st.where.column + "' with that value");
    }

    // collect matching rows
    vector<vector<string>> result;
    for (const auto& row : t.rows) {
        if (st.hasWhere && !matches(row[whereIdx], st.where.op, st.where.value)) continue;
        vector<string> out;
        for (int c : showCols) out.push_back(valueText(row[c]));
        result.push_back(out);
    }

    // work out the width of each column so the table lines up
    vector<size_t> width;
    for (int c : showCols) width.push_back(t.columns[c].name.size());
    for (const auto& r : result)
        for (size_t i = 0; i < r.size(); i++)
            if (r[i].size() > width[i]) width[i] = r[i].size();

    ostringstream out;
    string line = "+";
    for (size_t w : width) line += string(w + 2, '-') + "+";

    out << line << "\n|";
    for (size_t i = 0; i < showCols.size(); i++) {
        string name = t.columns[showCols[i]].name;
        out << " " << name << string(width[i] - name.size(), ' ') << " |";
    }
    out << "\n" << line << "\n";

    for (const auto& r : result) {
        out << "|";
        for (size_t i = 0; i < r.size(); i++)
            out << " " << r[i] << string(width[i] - r[i].size(), ' ') << " |";
        out << "\n";
    }
    if (!result.empty()) out << line << "\n";

    out << result.size() << (result.size() == 1 ? " row" : " rows");
    return out.str();
}
