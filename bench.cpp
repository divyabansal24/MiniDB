// Benchmark: how much faster is SELECT ... WHERE id = X with the B+ tree index?
// Build: g++ -O2 bench.cpp tokenizer.cpp parser.cpp executor.cpp storage.cpp btree.cpp -o bench
// Run:   .\bench            (100000 rows)
//        .\bench 500000     (any number of rows)
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include "tokenizer.h"
#include "parser.h"
#include "executor.h"

using namespace std;
using Clock = chrono::steady_clock;

static string run(Database& db, const string& sql) {
    vector<Token> tokens = tokenize(sql);
    Parser parser(tokens);
    return db.execute(parser.parse());
}

static double msSince(Clock::time_point start) {
    return chrono::duration<double, milli>(Clock::now() - start).count();
}

int main(int argc, char* argv[]) {
    int n = argc > 1 ? atoi(argv[1]) : 100000;
    if (n < 1000) n = 1000;
    const int lookups = 200;
    const string folder = "bench_data";

    filesystem::remove_all(folder);
    mt19937 rng(7);

    // ids 1..n in random order, so the table is not already sorted
    vector<int> ids(n);
    for (int i = 0; i < n; i++) ids[i] = i + 1;
    shuffle(ids.begin(), ids.end(), rng);

    vector<int> targets(lookups);
    for (int& x : targets) x = rng() % n + 1;

    double insertMs, scanMs, buildMs, indexMs, rangeScanMs, rangeIndexMs;
    {
        Database db(folder);
        run(db, "CREATE TABLE people (id INT, age INT, name TEXT)");

        cout << "Inserting " << n << " rows..." << endl;
        auto start = Clock::now();
        for (int i = 0; i < n; i++) {
            string sql = "INSERT INTO people VALUES (" + to_string(ids[i]) + ", " +
                         to_string(18 + rng() % 50) + ", 'person" + to_string(ids[i]) + "')";
            run(db, sql);
        }
        insertMs = msSince(start);

        cout << "Running " << lookups << " lookups without index..." << endl;
        start = Clock::now();
        for (int x : targets) run(db, "SELECT name FROM people WHERE id = " + to_string(x));
        scanMs = msSince(start) / lookups;

        start = Clock::now();
        for (int i = 0; i < 20; i++) run(db, "SELECT name FROM people WHERE id < 100");
        rangeScanMs = msSince(start) / 20;

        cout << "Building index..." << endl;
        start = Clock::now();
        string msg = run(db, "CREATE INDEX ON people (id)");
        buildMs = msSince(start);
        cout << "  " << msg << endl;

        cout << "Running " << lookups << " lookups with index..." << endl;
        start = Clock::now();
        for (int x : targets) run(db, "SELECT name FROM people WHERE id = " + to_string(x));
        indexMs = msSince(start) / lookups;

        start = Clock::now();
        for (int i = 0; i < 20; i++) run(db, "SELECT name FROM people WHERE id < 100");
        rangeIndexMs = msSince(start) / 20;
    }
    filesystem::remove_all(folder);

    char buf[300];
    cout << "\nResults for " << n << " rows\n";
    cout << "+---------------------------+--------------+--------------+----------+\n";
    cout << "| Query                     | Full scan    | B+ tree      | Speedup  |\n";
    cout << "+---------------------------+--------------+--------------+----------+\n";
    snprintf(buf, sizeof(buf), "| WHERE id = X  (1 row)     | %9.3f ms | %9.4f ms | %6.0fx  |\n",
             scanMs, indexMs, scanMs / indexMs);
    cout << buf;
    snprintf(buf, sizeof(buf), "| WHERE id < 100 (99 rows)  | %9.3f ms | %9.4f ms | %6.0fx  |\n",
             rangeScanMs, rangeIndexMs, rangeScanMs / rangeIndexMs);
    cout << buf;
    cout << "+---------------------------+--------------+--------------+----------+\n";
    snprintf(buf, sizeof(buf), "Inserting %d rows took %.0f ms, building the index took %.1f ms\n",
             n, insertMs, buildMs);
    cout << buf;
    return 0;
}
