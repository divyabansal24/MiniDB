#pragma once
#include <fstream>
#include <map>
#include <memory>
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
//
// Indexes are not saved, only the list of indexed columns (data/<table>.idx,
// one column per line). The trees are rebuilt from the rows on startup.

class Storage {
public:
    Storage(const std::string& folder);

    void createTableFile(const Table& t);
    void appendRow(const Table& t, const std::vector<Value>& row);
    void addIndex(const std::string& table, const std::string& column);
    std::vector<std::string> loadIndexes(const std::string& table);
    std::map<std::string, Table> loadAll();

private:
    std::string folder;
    // files stay open after the first insert, so we don't reopen them every time
    std::map<std::string, std::unique_ptr<std::ofstream>> openFiles;
    std::string pathFor(const std::string& table);
};
