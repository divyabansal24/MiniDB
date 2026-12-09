#include "parser.h"
#include <stdexcept>

using namespace std;

Parser::Parser(const vector<Token>& t) : tokens(t) {}

const Token& Parser::peek() {
    return tokens[pos];
}

Token Parser::next() {
    Token t = tokens[pos];
    if (t.type != TokenType::END) pos++;
    return t;
}

bool Parser::isKeyword(const string& word) {
    return peek().type == TokenType::KEYWORD && peek().value == word;
}

bool Parser::isSymbol(const string& sym) {
    return peek().type == TokenType::SYMBOL && peek().value == sym;
}

void Parser::expectKeyword(const string& word) {
    if (!isKeyword(word)) {
        string got = peek().type == TokenType::END ? "end of query" : "'" + peek().value + "'";
        throw runtime_error("Expected " + word + " but got " + got);
    }
    next();
}

void Parser::expectSymbol(const string& sym) {
    if (!isSymbol(sym)) {
        string got = peek().type == TokenType::END ? "end of query" : "'" + peek().value + "'";
        throw runtime_error("Expected '" + sym + "' but got " + got);
    }
    next();
}

string Parser::expectName() {
    if (peek().type != TokenType::IDENTIFIER) {
        string got = peek().type == TokenType::END ? "end of query" : "'" + peek().value + "'";
        throw runtime_error("Expected a name but got " + got);
    }
    return next().value;
}

// a column can be written as  name  or  table.name
string Parser::readColumnName() {
    string name = expectName();
    if (isSymbol(".")) {
        next();
        name += "." + expectName();
    }
    return name;
}

Value Parser::readValue() {
    Token t = next();
    Value v;
    if (t.type == TokenType::NUMBER) {
        v.isNumber = true;
        v.num = stoll(t.value);
    } else if (t.type == TokenType::STRING) {
        v.text = t.value;
    } else {
        throw runtime_error("Expected a number or 'text' but got '" + t.value + "'");
    }
    return v;
}

Statement Parser::parse() {
    Statement st;
    if (isKeyword("CREATE")) st = parseCreate();
    else if (isKeyword("INSERT")) st = parseInsert();
    else if (isKeyword("SELECT")) st = parseSelect();
    else throw runtime_error("Query must start with CREATE, INSERT or SELECT");

    // semicolon at the end is optional
    if (isSymbol(";")) next();
    if (peek().type != TokenType::END)
        throw runtime_error("Unexpected '" + peek().value + "' after end of query");
    return st;
}

// CREATE TABLE students (id INT, name TEXT)
// CREATE INDEX ON students (id)
Statement Parser::parseCreate() {
    Statement st;
    expectKeyword("CREATE");

    if (isKeyword("INDEX")) {
        next();
        st.type = StmtType::CREATE_INDEX;
        expectKeyword("ON");
        st.table = expectName();
        expectSymbol("(");
        st.indexColumn = expectName();
        expectSymbol(")");
        return st;
    }

    st.type = StmtType::CREATE;
    expectKeyword("TABLE");
    st.table = expectName();
    expectSymbol("(");

    while (true) {
        Column col;
        col.name = expectName();
        if (isKeyword("INT") || isKeyword("TEXT")) col.type = next().value;
        else throw runtime_error("Column '" + col.name + "' needs a type (INT or TEXT)");
        st.columns.push_back(col);

        if (isSymbol(",")) { next(); continue; }
        break;
    }
    expectSymbol(")");
    return st;
}

// INSERT INTO students VALUES (1, 'Divya')
Statement Parser::parseInsert() {
    Statement st;
    st.type = StmtType::INSERT;
    expectKeyword("INSERT");
    expectKeyword("INTO");
    st.table = expectName();
    expectKeyword("VALUES");
    expectSymbol("(");

    while (true) {
        st.values.push_back(readValue());
        if (isSymbol(",")) { next(); continue; }
        break;
    }
    expectSymbol(")");
    return st;
}

// SELECT name, id FROM students WHERE id >= 5
// SELECT students.name, marks.score FROM students JOIN marks ON students.id = marks.student_id
Statement Parser::parseSelect() {
    Statement st;
    st.type = StmtType::SELECT;
    expectKeyword("SELECT");

    if (isSymbol("*")) {
        next();
    } else {
        while (true) {
            st.selectCols.push_back(readColumnName());
            if (isSymbol(",")) { next(); continue; }
            break;
        }
    }

    expectKeyword("FROM");
    st.table = expectName();

    if (isKeyword("JOIN")) {
        next();
        st.hasJoin = true;
        st.joinTable = expectName();
        expectKeyword("ON");
        st.joinLeft = readColumnName();
        expectSymbol("=");
        st.joinRight = readColumnName();
    }

    if (isKeyword("WHERE")) {
        next();
        st.hasWhere = true;
        st.where.column = readColumnName();

        string op = peek().value;
        if (peek().type != TokenType::SYMBOL ||
            (op != "=" && op != "!=" && op != "<" && op != ">" && op != "<=" && op != ">="))
            throw runtime_error("Expected a comparison like = or > after '" + st.where.column + "'");
        st.where.op = next().value;
        st.where.value = readValue();
    }
    return st;
}
