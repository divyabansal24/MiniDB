#include <iostream>
#include "tokenizer.h"
#include "parser.h"
#include "executor.h"
using namespace std;

int main() {
    cout << "MiniDB v0.5 - type 'exit' to quit" << endl;
    Database db("data");
    cout << "Loaded " << db.tableCount() << " table(s) from disk." << endl;
    string line;

    while (true) {
        cout << "MiniDB> ";
        if (!getline(cin, line)) break;
        if (line == "exit") break;
        if (line.empty()) continue;

        try {
            vector<Token> tokens = tokenize(line);
            Parser parser(tokens);
            Statement st = parser.parse();
            cout << db.execute(st) << endl;
        } catch (const exception& e) {
            cout << "Error: " << e.what() << endl;
        }
    }

    cout << "Bye!" << endl;
    return 0;
}
