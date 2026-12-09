#pragma once
#include <map>
#include <string>
#include <vector>
#include "parser.h"

struct Table {
    std::string name;
    std::vector<Column> columns;
    std::vector<std::vector<Value>> rows;

    int columnIndex(const std::string& col) const;
};

class Database {
public:
    std::string execute(const Statement& st);

private:
    std::map<std::string, Table> tables;

    std::string runCreate(const Statement& st);
    std::string runInsert(const Statement& st);
    std::string runSelect(const Statement& st);

    Table& getTable(const std::string& name);
};
