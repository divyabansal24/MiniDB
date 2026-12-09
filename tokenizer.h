#pragma once
#include <string>
#include <vector>

enum class TokenType { KEYWORD, IDENTIFIER, NUMBER, STRING, SYMBOL, END };

struct Token {
    TokenType type;
    std::string value;
};

std::vector<Token> tokenize(const std::string& sql);
std::string tokenTypeName(TokenType type);
