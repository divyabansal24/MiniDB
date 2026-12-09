# MiniDB

A small relational database written from scratch in C++17. No database libraries, only the standard library.

I built this to understand what actually happens inside a database when you run a query: how SQL text gets parsed, how rows are stored on disk, and why an index makes lookups fast.

```
MiniDB> CREATE TABLE students (id INT, name TEXT, cgpa INT);
Table 'students' created.
MiniDB> INSERT INTO students VALUES (1, 'Divya', 9);
1 row inserted.
MiniDB> SELECT name, cgpa FROM students WHERE cgpa >= 8;
+-------+------+
| name  | cgpa |
+-------+------+
| Divya | 9    |
+-------+------+
1 row (full scan of 1 rows, 0.004 ms)
```

## Features

- `CREATE TABLE` with `INT` and `TEXT` columns
- `INSERT INTO ... VALUES (...)` with type checking
- `SELECT` with `*` or column list, `WHERE` with `= != < > <= >=`
- `JOIN ... ON` between two tables (hash join)
- `CREATE INDEX ON table (column)` builds a B+ tree on an INT column
- `SELECT ... WHERE` uses the index automatically for `= < > <= >=`
- Tables are saved to disk and loaded back on startup
- Clear error messages for wrong queries (`Expected FROM but got 'students'`)

## How a query runs

```
SQL text
   |
   v
Tokenizer   (tokenizer.cpp)   splits text into keywords, names, numbers, text, symbols
   |
   v
Parser      (parser.cpp)      checks the grammar and builds a Statement struct
   |
   v
Executor    (executor.cpp)    runs it: picks index or full scan, does the join, prints the table
   |            |
   v            v
Storage      B+ Tree
(storage.cpp)  (btree.cpp)
```

## Design notes

**Parser.** Hand-written recursive descent parser, one function per statement type (`parseCreate`, `parseInsert`, `parseSelect`).

**Storage.** Each table is one binary file `data/<table>.tbl`: a header with the column names and types, then the rows. INT is stored as 8 bytes, TEXT as a 4-byte length followed by the characters. New rows are appended to the end of the file. If the program stops in the middle of writing a row, the half-written row is ignored on the next load.

**B+ tree index.** Up to 32 keys per node, so 100,000 rows fit in a tree of height 4. Leaves are linked left to right, so a range query finds the first key and then walks along the leaves. A key can map to many rows (duplicates are allowed). Only the list of indexed columns is saved (`data/<table>.idx`); the trees are rebuilt from the rows on startup.

**JOIN.** Hash join: the second table is put in a hash map by the join column, then the first table is scanned once. This is O(n + m) instead of O(n * m) for nested loops.

**Testing.** `test_btree.cpp` inserts 20,000 random keys (with duplicates) for node sizes 3, 4, 5 and 32, then checks every point lookup and 300 random range queries against `std::multimap`.

## Benchmark

`bench.cpp` inserts 100,000 rows with shuffled ids, then times the same queries with and without the index (average over 200 lookups).

Results on my laptop (Windows, GCC 16.2, `-O2`), 100,000 rows:

| Query | Full scan | B+ tree index | Speedup |
|---|---|---|---|
| `WHERE id = X` (1 row) | 2.343 ms | 0.0066 ms | **354x** |
| `WHERE id < 100` (99 rows) | 1.680 ms | 0.0229 ms | **73x** |

- Tree height for 100,000 rows: 4
- Inserting 100,000 rows: 684 ms
- Building the index: 114 ms

Numbers change from machine to machine; run `.\bench` to get your own.

## Build and run

Needs g++ with C++17 (I used GCC from MSYS2 on Windows).

```
build.bat
.\minidb
```

Or by hand:

```
g++ -std=c++17 -O2 main.cpp tokenizer.cpp parser.cpp executor.cpp storage.cpp btree.cpp -o minidb
```

Other programs:

```
.\test_btree      runs the B+ tree tests
.\bench           runs the benchmark (100000 rows)
.\bench 500000    benchmark with any number of rows
```

## Files

| File | What it does |
|---|---|
| `tokenizer.h/.cpp` | Splits SQL text into tokens |
| `parser.h/.cpp` | Turns tokens into a `Statement` |
| `executor.h/.cpp` | Runs statements, holds tables in memory |
| `storage.h/.cpp` | Reads and writes table files |
| `btree.h/.cpp` | B+ tree used for indexes |
| `main.cpp` | The `MiniDB>` prompt |
| `test_btree.cpp` | Tests for the B+ tree |
| `bench.cpp` | Index vs full scan benchmark |

## Limitations

Things a real database has that this does not (yet):

- No `UPDATE` or `DELETE`
- No transactions or multiple users at the same time
- Indexes only on INT columns, and the tree lives in memory (rebuilt on startup)
- One `JOIN` per query, one condition in `WHERE` (no `AND` / `OR`)
- No negative numbers in SQL

Next I would like to add `DELETE`, `AND` in `WHERE`, and store the B+ tree pages on disk.
