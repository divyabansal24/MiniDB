#pragma once
#include <map>
#include <string>
#include <vector>
#include "parser.h"

struct Table;

// Each table is saved as one file: data/<table>.tbl
//
// File layout:
//   "MDB1"                     4 bytes, to recognise our files
//   column count               4 bytes
//   for each column: name, type (each as 4-byte length + characters)
//   rows, one after another until the end of the file
//     INT  -> 8 bytes
//     TEXT -> 4-byte length + characters

class Storage {
public:
    Storage(const std::string& folder);

    void createTableFile(const Table& t);
    void appendRow(const Table& t, const std::vector<Value>& row);
    std::map<std::string, Table> loadAll();

private:
    std::string folder;
    std::string pathFor(const std::string& table);
};
