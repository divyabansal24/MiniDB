#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "parser.h"
#include "storage.h"
#include "btree.h"

struct Table {
    std::string name;
    std::vector<Column> columns;
    std::vector<std::vector<Value>> rows;

    // column name -> B+ tree on that column
    std::map<std::string, std::shared_ptr<BPlusTree>> indexes;

    int columnIndex(const std::string& col) const;
};

class Database {
public:
    Database(const std::string& folder);
    std::string execute(const Statement& st);
    size_t tableCount() const { return tables.size(); }

private:
    Storage storage;
    std::map<std::string, Table> tables;

    std::string runCreate(const Statement& st);
    std::string runCreateIndex(const Statement& st);
    std::string runInsert(const Statement& st);
    std::string runSelect(const Statement& st);

    void buildIndex(Table& t, const std::string& column);
    Table& getTable(const std::string& name);
};
