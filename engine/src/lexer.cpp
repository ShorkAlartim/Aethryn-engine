#include "aethryn/lexer.hpp"

#include "aethryn/errors.hpp"

#include <cctype>
#include <cstdlib>
#include <unordered_set>

namespace aethryn {

namespace {

const std::unordered_set<std::string>& keywords() {
    static const std::unordered_set<std::string> kw = {
        "app", "config", "scene", "entity", "prefab", "component",
        "on", "fn", "let", "var", "const", "if", "else", "while", "for", "in",
        "return", "break", "continue", "true", "false", "nil", "and", "or", "not",
    };
    return kw;
}

} // namespace

const char* tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::End: return "end of file";
        case TokenType::Identifier: return "identifier";
        case TokenType::Number: return "number";
        case TokenType::String: return "string";
        case TokenType::Keyword: return "keyword";
        case TokenType::LParen: return "'('";
        case TokenType::RParen: return "')'";
        case TokenType::LBrace: return "'{'";
        case TokenType::RBrace: return "'}'";
        case TokenType::LBracket: return "'['";
        case TokenType::RBracket: return "']'";
        case TokenType::Comma: return "','";
        case TokenType::Colon: return "':'";
        case TokenType::Dot: return "'.'";
        case TokenType::DotDot: return "'..'";
        case TokenType::DotDotLess: return "'..<'";
        case TokenType::Semicolon: return "';'";
        case TokenType::Plus: return "'+'";
        case TokenType::Minus: return "'-'";
        case TokenType::Star: return "'*'";
        case TokenType::Slash: return "'/'";
        case TokenType::Percent: return "'%'";
        case TokenType::Assign: return "'='";
        case TokenType::Equal: return "'=='";
        case TokenType::NotEqual: return "'!='";
        case TokenType::Less: return "'<'";
        case TokenType::LessEqual: return "'<='";
        case TokenType::Greater: return "'>'";
        case TokenType::GreaterEqual: return "'>='";
        case TokenType::AndAnd: return "'&&'";
        case TokenType::OrOr: return "'||'";
        case TokenType::Bang: return "'!'";
        case TokenType::PlusAssign: return "'+='";
        case TokenType::MinusAssign: return "'-='";
        case TokenType::StarAssign: return "'*='";
        case TokenType::SlashAssign: return "'/='";
        case TokenType::PercentAssign: return "'%='";
    }
    return "token";
}

bool isKeyword(const std::string& text) {
    return keywords().find(text) != keywords().end();
}

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

char Lexer::peek(size_t offset) const {
    const size_t index = pos_ + offset;
    return index < source_.size() ? source_[index] : '\0';
}

char Lexer::advance() {
    const char c = source_[pos_++];
    if (c == '\n') {
        ++line_;
        column_ = 1;
    } else {
        ++column_;
    }
    return c;
}

bool Lexer::match(char expected) {
    if (atEnd() || source_[pos_] != expected) {
        return false;
    }
    advance();
    return true;
}

Token Lexer::makeToken(TokenType type, std::string text, int line, int column) const {
    Token token;
    token.type = type;
    token.text = std::move(text);
    token.line = line;
    token.column = column;
    return token;
}

void Lexer::skipWhitespaceAndComments() {
    for (;;) {
        while (!atEnd() && std::isspace(static_cast<unsigned char>(peek()))) {
            advance();
        }
        if (peek() == '/' && peek(1) == '/') {
            while (!atEnd() && peek() != '\n') {
                advance();
            }
            continue;
        }
        if (peek() == '/' && peek(1) == '*') {
            const int startLine = line_;
            const int startColumn = column_;
            advance();
            advance();
            while (!atEnd() && !(peek() == '*' && peek(1) == '/')) {
                advance();
            }
            if (atEnd()) {
                throw LexError("unterminated block comment", startLine, startColumn);
            }
            advance();
            advance();
            continue;
        }
        break;
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    for (;;) {
        skipWhitespaceAndComments();
        if (atEnd()) {
            tokens.push_back(makeToken(TokenType::End, "", line_, column_));
            break;
        }

        const int startLine = line_;
        const int startColumn = column_;
        const char c = peek();

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            std::string text;
            while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') {
                text.push_back(advance());
            }
            tokens.push_back(makeToken(isKeyword(text) ? TokenType::Keyword : TokenType::Identifier,
                                       text, startLine, startColumn));
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(c))) {
            std::string text;
            while (std::isdigit(static_cast<unsigned char>(peek()))) {
                text.push_back(advance());
            }
            if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
                text.push_back(advance());
                while (std::isdigit(static_cast<unsigned char>(peek()))) {
                    text.push_back(advance());
                }
            }
            if (peek() == 'e' || peek() == 'E') {
                const char next = peek(1);
                if (std::isdigit(static_cast<unsigned char>(next)) ||
                    ((next == '+' || next == '-') && std::isdigit(static_cast<unsigned char>(peek(2))))) {
                    text.push_back(advance());
                    if (peek() == '+' || peek() == '-') {
                        text.push_back(advance());
                    }
                    while (std::isdigit(static_cast<unsigned char>(peek()))) {
                        text.push_back(advance());
                    }
                }
            }
            Token token = makeToken(TokenType::Number, text, startLine, startColumn);
            token.number = std::strtod(text.c_str(), nullptr);
            tokens.push_back(std::move(token));
            continue;
        }

        if (c == '"' || c == '\'') {
            const char quote = advance();
            std::string text;
            while (!atEnd() && peek() != quote) {
                char ch = advance();
                if (ch == '\\') {
                    if (atEnd()) break;
                    const char esc = advance();
                    switch (esc) {
                        case 'n': text.push_back('\n'); break;
                        case 't': text.push_back('\t'); break;
                        case 'r': text.push_back('\r'); break;
                        case '0': text.push_back('\0'); break;
                        case '\\': text.push_back('\\'); break;
                        case '"': text.push_back('"'); break;
                        case '\'': text.push_back('\''); break;
                        default: text.push_back(esc); break;
                    }
                } else {
                    text.push_back(ch);
                }
            }
            if (atEnd()) {
                throw LexError("unterminated string literal", startLine, startColumn);
            }
            advance(); // closing quote
            tokens.push_back(makeToken(TokenType::String, text, startLine, startColumn));
            continue;
        }

        advance();
        switch (c) {
            case '(': tokens.push_back(makeToken(TokenType::LParen, "(", startLine, startColumn)); break;
            case ')': tokens.push_back(makeToken(TokenType::RParen, ")", startLine, startColumn)); break;
            case '{': tokens.push_back(makeToken(TokenType::LBrace, "{", startLine, startColumn)); break;
            case '}': tokens.push_back(makeToken(TokenType::RBrace, "}", startLine, startColumn)); break;
            case '[': tokens.push_back(makeToken(TokenType::LBracket, "[", startLine, startColumn)); break;
            case ']': tokens.push_back(makeToken(TokenType::RBracket, "]", startLine, startColumn)); break;
            case ',': tokens.push_back(makeToken(TokenType::Comma, ",", startLine, startColumn)); break;
            case ':': tokens.push_back(makeToken(TokenType::Colon, ":", startLine, startColumn)); break;
            case ';': tokens.push_back(makeToken(TokenType::Semicolon, ";", startLine, startColumn)); break;
            case '+':
                if (match('=')) tokens.push_back(makeToken(TokenType::PlusAssign, "+=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Plus, "+", startLine, startColumn));
                break;
            case '-':
                if (match('=')) tokens.push_back(makeToken(TokenType::MinusAssign, "-=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Minus, "-", startLine, startColumn));
                break;
            case '*':
                if (match('=')) tokens.push_back(makeToken(TokenType::StarAssign, "*=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Star, "*", startLine, startColumn));
                break;
            case '/':
                if (match('=')) tokens.push_back(makeToken(TokenType::SlashAssign, "/=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Slash, "/", startLine, startColumn));
                break;
            case '%':
                if (match('=')) tokens.push_back(makeToken(TokenType::PercentAssign, "%=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Percent, "%", startLine, startColumn));
                break;
            case '=':
                if (match('=')) tokens.push_back(makeToken(TokenType::Equal, "==", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Assign, "=", startLine, startColumn));
                break;
            case '!':
                if (match('=')) tokens.push_back(makeToken(TokenType::NotEqual, "!=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Bang, "!", startLine, startColumn));
                break;
            case '<':
                if (match('=')) tokens.push_back(makeToken(TokenType::LessEqual, "<=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Less, "<", startLine, startColumn));
                break;
            case '>':
                if (match('=')) tokens.push_back(makeToken(TokenType::GreaterEqual, ">=", startLine, startColumn));
                else tokens.push_back(makeToken(TokenType::Greater, ">", startLine, startColumn));
                break;
            case '&':
                if (match('&')) tokens.push_back(makeToken(TokenType::AndAnd, "&&", startLine, startColumn));
                else throw LexError("unexpected '&' (use '&&' or 'and')", startLine, startColumn);
                break;
            case '|':
                if (match('|')) tokens.push_back(makeToken(TokenType::OrOr, "||", startLine, startColumn));
                else throw LexError("unexpected '|' (use '||' or 'or')", startLine, startColumn);
                break;
            case '.':
                if (peek() == '.' && peek(1) == '<') {
                    advance();
                    advance();
                    tokens.push_back(makeToken(TokenType::DotDotLess, "..<", startLine, startColumn));
                } else if (peek() == '.') {
                    advance();
                    tokens.push_back(makeToken(TokenType::DotDot, "..", startLine, startColumn));
                } else {
                    tokens.push_back(makeToken(TokenType::Dot, ".", startLine, startColumn));
                }
                break;
            default:
                throw LexError(std::string("unexpected character '") + c + "'", startLine, startColumn);
        }
    }
    return tokens;
}

} // namespace aethryn
