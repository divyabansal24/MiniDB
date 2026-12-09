#include <iostream>
#include "tokenizer.h"
#include "parser.h"
using namespace std;

string valueToString(const Value& v) {
    if (v.isNumber) return to_string(v.num);
    return "'" + v.text + "'";
}

void printStatement(const Statement& st) {
    if (st.type == StmtType::CREATE) {
        cout << "  CREATE table '" << st.table << "' with columns:" << endl;
        for (const Column& c : st.columns)
            cout << "    " << c.name << " (" << c.type << ")" << endl;
    }
    else if (st.type == StmtType::INSERT) {
        cout << "  INSERT into '" << st.table << "' values: ";
        for (size_t i = 0; i < st.values.size(); i++) {
            if (i > 0) cout << ", ";
            cout << valueToString(st.values[i]);
        }
        cout << endl;
    }
    else {
        cout << "  SELECT ";
        if (st.selectCols.empty()) cout << "*";
        for (size_t i = 0; i < st.selectCols.size(); i++) {
            if (i > 0) cout << ", ";
            cout << st.selectCols[i];
        }
        cout << " from '" << st.table << "'";
        if (st.hasWhere)
            cout << " where " << st.where.column << " " << st.where.op << " " << valueToString(st.where.value);
        cout << endl;
    }
}

int main() {
    cout << "MiniDB v0.2 - type 'exit' to quit" << endl;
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
            printStatement(st);
        } catch (const exception& e) {
            cout << "Error: " << e.what() << endl;
        }
    }

    cout << "Bye!" << endl;
    return 0;
}
