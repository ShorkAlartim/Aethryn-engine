#pragma once

#include "aethryn/ast.hpp"
#include "aethryn/lexer.hpp"

#include <memory>
#include <vector>

namespace aethryn {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);
    std::unique_ptr<Program> parse();

private:
    std::vector<Token> tokens_;
    size_t pos_ = 0;

    const Token& peek(size_t offset = 0) const;
    const Token& previous() const;
    const Token& advance();
    bool check(TokenType type) const;
    bool checkKeyword(const std::string& word) const;
    bool match(TokenType type);
    bool matchKeyword(const std::string& word);
    const Token& expect(TokenType type, const std::string& message);
    const Token& expectIdentifier(const std::string& message);
    const Token& expectKeyword(const std::string& word, const std::string& message);
    void optionalSemicolon();

    [[noreturn]] void errorAt(const Token& token, const std::string& message) const;

    void parseTopLevel(Program& program);
    void parseApp(Program& program);
    void parseConfig(Program& program);
    void parseComponentDecl(Program& program);
    void parsePrefab(Program& program);
    void parseScene(Program& program);
    void parseFunction(Program& program);
    void parseHandler(Program& program);
    void parseGlobal(Program& program);

    ComponentInit parseComponentInit();
    EntityDecl parseEntityDecl();
    void parseFieldMap(std::map<std::string, ExprPtr>& fields);
    std::string parseFieldKey();

    std::vector<StmtPtr> parseBlock();
    StmtPtr parseStatement();
    StmtPtr parseLetOrVar(bool isConst);
    StmtPtr parseIf();
    StmtPtr parseWhile();
    StmtPtr parseFor();
    StmtPtr parseReturn();

    ExprPtr parseExpression();
    ExprPtr parseBinary(int minPrecedence);
    ExprPtr parseUnary();
    ExprPtr parsePostfix();
    ExprPtr parsePrimary();
    ExprPtr parseArrayLiteral();
    ExprPtr parseObjectLiteral();
    ExprPtr makeExpr(Expr::Kind kind, int line);
    int precedenceOf(const Token& token) const;
};

} // namespace aethryn
