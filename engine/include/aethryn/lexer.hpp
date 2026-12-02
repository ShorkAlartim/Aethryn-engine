#pragma once

#include <string>
#include <vector>

namespace aethryn {

enum class TokenType {
    End,
    Identifier,
    Number,
    String,
    Keyword,

    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Colon,
    Dot,
    DotDot,
    DotDotLess,
    Semicolon,

    Plus,
    Minus,
    Star,
    Slash,
    Percent,

    Assign,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,

    AndAnd,
    OrOr,
    Bang,

    PlusAssign,
    MinusAssign,
    StarAssign,
    SlashAssign,
    PercentAssign,
};

struct Token {
    TokenType type = TokenType::End;
    std::string text;
    double number = 0.0;
    int line = 1;
    int column = 1;
};

const char* tokenTypeName(TokenType type);
bool isKeyword(const std::string& text);

class Lexer {
public:
    explicit Lexer(std::string source);
    std::vector<Token> tokenize();

private:
    std::string source_;
    size_t pos_ = 0;
    int line_ = 1;
    int column_ = 1;

    bool atEnd() const { return pos_ >= source_.size(); }
    char peek(size_t offset = 0) const;
    char advance();
    bool match(char expected);
    void skipWhitespaceAndComments();
    Token makeToken(TokenType type, std::string text, int line, int column) const;
};

} // namespace aethryn
