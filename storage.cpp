#include "storage.h"
#include "executor.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace std;
namespace fs = std::filesystem;

static const char MAGIC[4] = {'M', 'D', 'B', '1'};

static void writeInt32(ofstream& f, uint32_t x) {
    f.write((const char*)&x, sizeof(x));
}

static void writeInt64(ofstream& f, int64_t x) {
    f.write((const char*)&x, sizeof(x));
}

static void writeString(ofstream& f, const string& s) {
    writeInt32(f, (uint32_t)s.size());
    f.write(s.data(), s.size());
}

static bool readInt32(ifstream& f, uint32_t& x) {
    return (bool)f.read((char*)&x, sizeof(x));
}

static bool readInt64(ifstream& f, int64_t& x) {
    return (bool)f.read((char*)&x, sizeof(x));
}

static bool readString(ifstream& f, string& s) {
    uint32_t len;
    if (!readInt32(f, len)) return false;
    if (len > 10'000'000) return false;   // clearly broken file
    s.resize(len);
    return len == 0 || (bool)f.read(&s[0], len);
}

Storage::Storage(const string& dir) : folder(dir) {
    fs::create_directories(folder);
}

string Storage::pathFor(const string& table) {
    return (fs::path(folder) / (table + ".tbl")).string();
}

void Storage::createTableFile(const Table& t) {
    openFiles.erase(t.name);
    ofstream f(pathFor(t.name), ios::binary | ios::trunc);
    if (!f) throw runtime_error("Could not create file for table '" + t.name + "'");

    f.write(MAGIC, 4);
    writeInt32(f, (uint32_t)t.columns.size());
    for (const Column& c : t.columns) {
        writeString(f, c.name);
        writeString(f, c.type);
    }
}

void Storage::appendRow(const Table& t, const vector<Value>& row) {
    auto& file = openFiles[t.name];
    if (!file) {
        file = make_unique<ofstream>(pathFor(t.name), ios::binary | ios::app);
        if (!*file) {
            openFiles.erase(t.name);
            throw runtime_error("Could not open file for table '" + t.name + "'");
        }
    }
    ofstream& f = *file;

    for (size_t i = 0; i < row.size(); i++) {
        if (t.columns[i].type == "INT") writeInt64(f, row[i].num);
        else writeString(f, row[i].text);
    }
    f.flush();
}

void Storage::addIndex(const string& table, const string& column) {
    ofstream f((fs::path(folder) / (table + ".idx")).string(), ios::app);
    if (!f) throw runtime_error("Could not save index for table '" + table + "'");
    f << column << "\n";
}

vector<string> Storage::loadIndexes(const string& table) {
    vector<string> cols;
    ifstream f((fs::path(folder) / (table + ".idx")).string());
    string line;
    while (getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) cols.push_back(line);
    }
    return cols;
}

map<string, Table> Storage::loadAll() {
    map<string, Table> tables;

    for (const auto& entry : fs::directory_iterator(folder)) {
        if (entry.path().extension() != ".tbl") continue;

        ifstream f(entry.path(), ios::binary);
        char magic[4];
        if (!f.read(magic, 4) || string(magic, 4) != string(MAGIC, 4)) {
            cout << "Skipping " << entry.path().filename().string() << " (not a MiniDB file)" << endl;
            continue;
        }

        Table t;
        t.name = entry.path().stem().string();

        uint32_t colCount;
        readInt32(f, colCount);
        for (uint32_t i = 0; i < colCount; i++) {
            Column c;
            readString(f, c.name);
            readString(f, c.type);
            t.columns.push_back(c);
        }

        // read rows until the file ends. If the last row is half written
        // (program closed in the middle), we just ignore it.
        while (true) {
            vector<Value> row;
            bool ok = true;
            for (const Column& c : t.columns) {
                Value v;
                if (c.type == "INT") {
                    int64_t n;
                    ok = readInt64(f, n);
                    v.isNumber = true;
                    v.num = n;
                } else {
                    ok = readString(f, v.text);
                }
                if (!ok) break;
                row.push_back(v);
            }
            if (!ok) break;
            t.rows.push_back(row);
        }

        tables[t.name] = t;
    }
    return tables;
}
