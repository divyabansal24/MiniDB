// Checks the B+ tree against std::multimap with lots of random data.
// Build: g++ test_btree.cpp btree.cpp -o test_btree
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include "btree.h"

using namespace std;

int main() {
    srand(42);
    for (int maxKeys : {3, 4, 5, 32}) {
        BPlusTree tree(maxKeys);
        multimap<long long, int> expected;

        for (int row = 0; row < 20000; row++) {
            long long key = rand() % 5000 - 2500;
            tree.insert(key, row);
            expected.insert({key, row});
        }

        // exact lookups
        for (long long key = -2600; key <= 2600; key++) {
            vector<int> got = tree.find(key);
            vector<int> want;
            auto r = expected.equal_range(key);
            for (auto it = r.first; it != r.second; ++it) want.push_back(it->second);
            sort(got.begin(), got.end());
            sort(want.begin(), want.end());
            if (got != want) {
                cout << "FAIL find(" << key << ") with maxKeys=" << maxKeys << endl;
                return 1;
            }
        }

        // range lookups
        for (int t = 0; t < 300; t++) {
            long long a = rand() % 6000 - 3000, b = rand() % 6000 - 3000;
            if (a > b) swap(a, b);
            bool li = rand() % 2, hi = rand() % 2;
            vector<int> got = tree.range(true, a, li, true, b, hi);
            vector<int> want;
            for (auto& [k, row] : expected)
                if ((k > a || (li && k == a)) && (k < b || (hi && k == b))) want.push_back(row);
            sort(got.begin(), got.end());
            sort(want.begin(), want.end());
            if (got != want) {
                cout << "FAIL range(" << a << ", " << b << ") with maxKeys=" << maxKeys << endl;
                return 1;
            }
        }
        cout << "maxKeys=" << maxKeys << ": OK, height " << tree.height()
             << ", " << tree.keyCount() << " different keys" << endl;
    }
    cout << "All B+ tree tests passed." << endl;
    return 0;
}
