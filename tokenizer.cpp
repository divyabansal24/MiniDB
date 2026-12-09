#include "tokenizer.h"
#include <cctype>
#include <stdexcept>
#include <unordered_set>

static const std::unordered_set<std::string> KEYWORDS = {
    "SELECT", "FROM", "WHERE", "INSERT", "INTO", "VALUES",
    "CREATE", "TABLE", "INT", "TEXT", "AND", "JOIN", "ON", "INDEX"
};

static std::string toUpper(std::string s) {
    for (char& c : s) c = std::toupper((unsigned char)c);
    return s;
}

std::vector<Token> tokenize(const std::string& sql) {
    std::vector<Token> tokens;
    size_t i = 0;

    while (i < sql.size()) {
        char c = sql[i];

        // 1. Skip spaces
        if (std::isspace((unsigned char)c)) {
            i++;
            continue;
        }

        // 2. Words: keywords (SELECT) or names (students)
        if (std::isalpha((unsigned char)c) || c == '_') {
            size_t start = i;
            while (i < sql.size() && (std::isalnum((unsigned char)sql[i]) || sql[i] == '_')) i++;
            std::string word = sql.substr(start, i - start);
            std::string upper = toUpper(word);
            if (KEYWORDS.count(upper)) tokens.push_back({TokenType::KEYWORD, upper});
            else tokens.push_back({TokenType::IDENTIFIER, word});
            continue;
        }

        // 3. Numbers: 5, 120
        if (std::isdigit((unsigned char)c)) {
            size_t start = i;
            while (i < sql.size() && std::isdigit((unsigned char)sql[i])) i++;
            tokens.push_back({TokenType::NUMBER, sql.substr(start, i - start)});
            continue;
        }

        // 4. Text in quotes: 'Divya'
        if (c == '\'') {
            i++;
            size_t start = i;
            while (i < sql.size() && sql[i] != '\'') i++;
            if (i >= sql.size()) throw std::runtime_error("Missing closing quote '");
            tokens.push_back({TokenType::STRING, sql.substr(start, i - start)});
            i++;
            continue;
        }

        // 5. Two-character symbols: <=  >=  !=
        if (i + 1 < sql.size()) {
            std::string two = sql.substr(i, 2);
            if (two == "<=" || two == ">=" || two == "!=") {
                tokens.push_back({TokenType::SYMBOL, two});
                i += 2;
                continue;
            }
        }

        // 6. One-character symbols: ( ) , ; * = < > .
        if (std::string("(),;*=<>.").find(c) != std::string::npos) {
            tokens.push_back({TokenType::SYMBOL, std::string(1, c)});
            i++;
            continue;
        }

        // 7. Anything else is an error
        throw std::runtime_error(std::string("Unknown character: ") + c);
    }

    tokens.push_back({TokenType::END, ""});
    return tokens;
}

std::string tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::KEYWORD:    return "KEYWORD";
        case TokenType::IDENTIFIER: return "NAME";
        case TokenType::NUMBER:     return "NUMBER";
        case TokenType::STRING:     return "TEXT";
        case TokenType::SYMBOL:     return "SYMBOL";
        case TokenType::END:        return "END";
    }
    return "?";
}
