#pragma once
#include <string>
#include <vector>
#include "tokenizer.h"

enum class StmtType { CREATE, CREATE_INDEX, INSERT, SELECT };

struct Column {
    std::string name;
    std::string type;   // INT or TEXT
};

struct Value {
    bool isNumber = false;
    long long num = 0;
    std::string text;
};

struct Condition {
    std::string column;
    std::string op;     // =, !=, <, >, <=, >=
    Value value;
};

struct Statement {
    StmtType type;
    std::string table;

    std::vector<Column> columns;        // CREATE TABLE
    std::vector<Value> values;          // INSERT
    std::vector<std::string> selectCols; // SELECT, empty means *. can be "name" or "students.name"
    std::string indexColumn;            // CREATE INDEX

    // SELECT ... FROM students JOIN marks ON students.id = marks.student_id
    bool hasJoin = false;
    std::string joinTable;
    std::string joinLeft;
    std::string joinRight;

    bool hasWhere = false;
    Condition where;
};

class Parser {
public:
    Parser(const std::vector<Token>& tokens);
    Statement parse();

private:
    std::vector<Token> tokens;
    size_t pos = 0;

    const Token& peek();
    Token next();
    bool isKeyword(const std::string& word);
    bool isSymbol(const std::string& sym);
    void expectKeyword(const std::string& word);
    void expectSymbol(const std::string& sym);
    std::string expectName();
    std::string readColumnName();
    Value readValue();

    Statement parseCreate();
    Statement parseInsert();
    Statement parseSelect();
};
