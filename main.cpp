#include <iostream>
#include "tokenizer.h"
using namespace std;

int main() {
    cout << "MiniDB v0.1 - type 'exit' to quit" << endl;
    string line;

    while (true) {
        cout << "MiniDB> ";
        if (!getline(cin, line)) break;
        if (line == "exit") break;
        if (line.empty()) continue;

        try {
            vector<Token> tokens = tokenize(line);
            for (const Token& t : tokens) {
                if (t.type == TokenType::END) break;
                cout << "  [" << tokenTypeName(t.type) << "] " << t.value << endl;
            }
        } catch (const exception& e) {
            cout << "Error: " << e.what() << endl;
        }
    }

    cout << "Bye!" << endl;
    return 0;
}
