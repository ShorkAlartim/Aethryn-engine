#include "aethryn/parser.hpp"

#include "aethryn/errors.hpp"

#include <sstream>

namespace aethryn {

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

const Token& Parser::peek(size_t offset) const {
    const size_t index = pos_ + offset;
    return index < tokens_.size() ? tokens_[index] : tokens_.back();
}

const Token& Parser::previous() const {
    return pos_ > 0 ? tokens_[pos_ - 1] : tokens_.front();
}

const Token& Parser::advance() {
    if (pos_ + 1 < tokens_.size()) {
        ++pos_;
    }
    return previous();
}

bool Parser::check(TokenType type) const {
    return peek().type == type;
}

bool Parser::checkKeyword(const std::string& word) const {
    return peek().type == TokenType::Keyword && peek().text == word;
}

bool Parser::match(TokenType type) {
    if (!check(type)) return false;
    advance();
    return true;
}

bool Parser::matchKeyword(const std::string& word) {
    if (!checkKeyword(word)) return false;
    advance();
    return true;
}

const Token& Parser::expect(TokenType type, const std::string& message) {
    if (!check(type)) {
        errorAt(peek(), message + ", got " + tokenTypeName(peek().type) +
                            (peek().text.empty() ? "" : " '" + peek().text + "'"));
    }
    return advance();
}

const Token& Parser::expectIdentifier(const std::string& message) {
    if (!check(TokenType::Identifier)) {
        errorAt(peek(), message + ", got " + tokenTypeName(peek().type) +
                            (peek().text.empty() ? "" : " '" + peek().text + "'"));
    }
    return advance();
}

const Token& Parser::expectKeyword(const std::string& word, const std::string& message) {
    if (!checkKeyword(word)) {
        errorAt(peek(), message + ", got " + tokenTypeName(peek().type) +
                            (peek().text.empty() ? "" : " '" + peek().text + "'"));
    }
    return advance();
}

void Parser::optionalSemicolon() {
    match(TokenType::Semicolon);
}

void Parser::errorAt(const Token& token, const std::string& message) const {
    throw ParseError(message, token.line, token.column);
}

std::unique_ptr<Program> Parser::parse() {
    auto program = std::make_unique<Program>();
    while (!check(TokenType::End)) {
        parseTopLevel(*program);
    }
    return program;
}

void Parser::parseTopLevel(Program& program) {
    if (matchKeyword("app")) {
        parseApp(program);
    } else if (matchKeyword("config")) {
        parseConfig(program);
    } else if (matchKeyword("component")) {
        parseComponentDecl(program);
    } else if (matchKeyword("prefab")) {
        parsePrefab(program);
    } else if (matchKeyword("scene")) {
        parseScene(program);
    } else if (matchKeyword("fn")) {
        parseFunction(program);
    } else if (matchKeyword("on")) {
        parseHandler(program);
    } else if (matchKeyword("let") || matchKeyword("const")) {
        parseGlobal(program);
    } else if (matchKeyword("var")) {
        parseGlobal(program);
    } else {
        errorAt(peek(), "expected a top-level declaration (app, config, scene, entity, prefab, component, fn, on, let, var)");
    }
    optionalSemicolon();
}

void Parser::parseApp(Program& program) {
    const Token& name = expect(TokenType::String, "expected application name string after 'app'");
    program.appName = name.text;
}

void Parser::parseConfig(Program& program) {
    program.config.line = peek().line;
    parseFieldMap(program.config.fields);
}

void Parser::parseComponentDecl(Program& program) {
    const Token& nameToken = expectIdentifier("expected component name after 'component'");
    ComponentDecl decl;
    decl.name = nameToken.text;
    decl.line = nameToken.line;
    parseFieldMap(decl.fields);
    if (program.components.find(decl.name) != program.components.end()) {
        errorAt(nameToken, "component '" + decl.name + "' is already declared");
    }
    program.components[decl.name] = std::move(decl);
}

void Parser::parsePrefab(Program& program) {
    const Token& nameToken = expectIdentifier("expected prefab name after 'prefab'");
    PrefabDecl decl;
    decl.name = nameToken.text;
    decl.line = nameToken.line;
    expect(TokenType::LBrace, "expected '{' after prefab name");
    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        decl.components.push_back(parseComponentInit());
    }
    expect(TokenType::RBrace, "expected '}' after prefab body");
    if (program.prefabs.find(decl.name) != program.prefabs.end()) {
        errorAt(nameToken, "prefab '" + decl.name + "' is already declared");
    }
    program.prefabs[decl.name] = std::move(decl);
}

void Parser::parseScene(Program& program) {
    const Token& nameToken = expectIdentifier("expected scene name after 'scene'");
    SceneDecl scene;
    scene.name = nameToken.text;
    scene.line = nameToken.line;
    expect(TokenType::LBrace, "expected '{' after scene name");

    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        if (check(TokenType::Identifier) && peek().text == "camera") {
            advance();
            if (match(TokenType::Colon)) {
                // camera: Camera { ... }
            }
            std::string type = "Camera";
            if (check(TokenType::Identifier)) {
                type = advance().text;
            }
            ComponentInit init;
            init.type = type;
            init.line = previous().line;
            parseFieldMap(init.fields);
            scene.camera = std::move(init);
            scene.hasCamera = true;
        } else if (check(TokenType::Identifier) && peek().text == "light") {
            advance();
            if (match(TokenType::Colon)) {
                // light: DirectionalLight { ... }
            }
            std::string type = "DirectionalLight";
            if (check(TokenType::Identifier)) {
                type = advance().text;
            }
            ComponentInit init;
            init.type = type;
            init.line = previous().line;
            parseFieldMap(init.fields);
            scene.light = std::move(init);
            scene.hasLight = true;
        } else if (matchKeyword("entity")) {
            scene.entities.push_back(parseEntityDecl());
        } else {
            errorAt(peek(), "expected 'camera', 'light' or 'entity' inside scene '" + scene.name + "'");
        }
    }
    expect(TokenType::RBrace, "expected '}' after scene body");

    for (const auto& existing : program.scenes) {
        if (existing.name == scene.name) {
            errorAt(nameToken, "scene '" + scene.name + "' is already declared");
        }
    }
    program.scenes.push_back(std::move(scene));
}

EntityDecl Parser::parseEntityDecl() {
    const Token& nameToken = expectIdentifier("expected entity name");
    EntityDecl entity;
    entity.name = nameToken.text;
    entity.line = nameToken.line;
    expect(TokenType::LBrace, "expected '{' after entity name");
    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        entity.components.push_back(parseComponentInit());
    }
    expect(TokenType::RBrace, "expected '}' after entity body");
    return entity;
}

ComponentInit Parser::parseComponentInit() {
    const Token& typeToken = expectIdentifier("expected component type");
    ComponentInit init;
    init.type = typeToken.text;
    init.line = typeToken.line;
    parseFieldMap(init.fields);
    return init;
}

std::string Parser::parseFieldKey() {
    if (check(TokenType::Identifier) || check(TokenType::String) || check(TokenType::Keyword)) {
        return advance().text;
    }
    errorAt(peek(), "expected a field name");
}

void Parser::parseFieldMap(std::map<std::string, ExprPtr>& fields) {
    expect(TokenType::LBrace, "expected '{'");
    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        const std::string key = parseFieldKey();
        if (!match(TokenType::Colon)) {
            expect(TokenType::Assign, "expected ':' or '=' after field name '" + key + "'");
        }
        fields[key] = parseExpression();
        optionalSemicolon();
        match(TokenType::Comma);
    }
    expect(TokenType::RBrace, "expected '}' after field list");
}

void Parser::parseFunction(Program& program) {
    const Token& nameToken = expectIdentifier("expected function name after 'fn'");
    FunctionDecl fn;
    fn.name = nameToken.text;
    fn.line = nameToken.line;
    expect(TokenType::LParen, "expected '(' after function name");
    if (!check(TokenType::RParen)) {
        do {
            fn.params.push_back(expectIdentifier("expected parameter name").text);
        } while (match(TokenType::Comma));
    }
    expect(TokenType::RParen, "expected ')' after function parameters");
    fn.body = parseBlock();
    if (program.functions.find(fn.name) != program.functions.end()) {
        errorAt(nameToken, "function '" + fn.name + "' is already declared");
    }
    program.functions[fn.name] = std::move(fn);
}

void Parser::parseHandler(Program& program) {
    const Token& kindToken = expectIdentifier("expected event name after 'on'");
    HandlerDecl handler;
    handler.kind = kindToken.text;
    handler.line = kindToken.line;

    if (match(TokenType::LParen)) {
        if (!check(TokenType::RParen)) {
            do {
                if (check(TokenType::String)) {
                    const std::string value = advance().text;
                    if (handler.filter.empty()) {
                        handler.filter = value;
                    } else {
                        handler.params.push_back(value);
                    }
                } else {
                    handler.params.push_back(expectIdentifier("expected parameter name or string filter").text);
                }
            } while (match(TokenType::Comma));
        }
        expect(TokenType::RParen, "expected ')' after event parameters");
    }

    if ((handler.kind == "key" || handler.kind == "event") && handler.filter.empty()) {
        errorAt(kindToken, "event '" + handler.kind + "' requires a string filter, e.g. on " +
                               handler.kind + "(\"Space\")");
    }
    if ((handler.kind == "collision" || handler.kind == "trigger") && handler.params.empty()) {
        handler.params = {"a", "b"};
    }

    handler.body = parseBlock();
    program.handlers.push_back(std::move(handler));
}

void Parser::parseGlobal(Program& program) {
    const std::string keyword = previous().text;
    const bool isConst = keyword != "var";
    program.globals.push_back(parseLetOrVar(isConst));
}

std::vector<StmtPtr> Parser::parseBlock() {
    expect(TokenType::LBrace, "expected '{'");
    std::vector<StmtPtr> body;
    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        body.push_back(parseStatement());
    }
    expect(TokenType::RBrace, "expected '}' after block");
    return body;
}

StmtPtr Parser::parseStatement() {
    if (matchKeyword("let") || matchKeyword("const")) {
        return parseLetOrVar(true);
    }
    if (matchKeyword("var")) {
        return parseLetOrVar(false);
    }
    if (matchKeyword("if")) {
        return parseIf();
    }
    if (matchKeyword("while")) {
        return parseWhile();
    }
    if (matchKeyword("for")) {
        return parseFor();
    }
    if (matchKeyword("return")) {
        return parseReturn();
    }
    if (matchKeyword("break")) {
        auto stmt = std::make_unique<Stmt>();
        stmt->kind = Stmt::Kind::Break;
        stmt->line = previous().line;
        optionalSemicolon();
        return stmt;
    }
    if (matchKeyword("continue")) {
        auto stmt = std::make_unique<Stmt>();
        stmt->kind = Stmt::Kind::Continue;
        stmt->line = previous().line;
        optionalSemicolon();
        return stmt;
    }
    if (check(TokenType::LBrace)) {
        auto stmt = std::make_unique<Stmt>();
        stmt->kind = Stmt::Kind::Block;
        stmt->line = peek().line;
        stmt->body = parseBlock();
        return stmt;
    }

    auto stmt = std::make_unique<Stmt>();
    stmt->line = peek().line;
    stmt->target = parseExpression();

    if (match(TokenType::Assign) || match(TokenType::PlusAssign) || match(TokenType::MinusAssign) ||
        match(TokenType::StarAssign) || match(TokenType::SlashAssign) || match(TokenType::PercentAssign)) {
        stmt->kind = Stmt::Kind::Assign;
        stmt->op = previous().text;
        stmt->value = parseExpression();
        optionalSemicolon();
        return stmt;
    }

    stmt->kind = Stmt::Kind::Expr;
    optionalSemicolon();
    return stmt;
}

StmtPtr Parser::parseLetOrVar(bool isConst) {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = isConst ? Stmt::Kind::Let : Stmt::Kind::Var;
    stmt->line = previous().line;
    stmt->name = expectIdentifier("expected variable name").text;
    expect(TokenType::Assign, "expected '=' after variable name '" + stmt->name + "'");
    stmt->value = parseExpression();
    optionalSemicolon();
    return stmt;
}

StmtPtr Parser::parseIf() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = Stmt::Kind::If;
    stmt->line = previous().line;
    stmt->cond = parseExpression();
    stmt->body = parseBlock();
    if (matchKeyword("else")) {
        if (checkKeyword("if")) {
            advance();
            stmt->otherwise.push_back(parseIf());
        } else {
            stmt->otherwise = parseBlock();
        }
    }
    return stmt;
}

StmtPtr Parser::parseWhile() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = Stmt::Kind::While;
    stmt->line = previous().line;
    stmt->cond = parseExpression();
    stmt->body = parseBlock();
    return stmt;
}

StmtPtr Parser::parseFor() {
    auto stmt = std::make_unique<Stmt>();
    stmt->line = previous().line;
    stmt->name = expectIdentifier("expected loop variable name").text;
    expectKeyword("in", "expected 'in' in for loop");
    ExprPtr iterable = parseExpression();
    if (iterable->kind == Expr::Kind::Binary && (iterable->text == ".." || iterable->text == "..<")) {
        stmt->kind = Stmt::Kind::ForRange;
        stmt->inclusive = iterable->text == "..";
        stmt->from = std::move(iterable->a);
        stmt->to = std::move(iterable->b);
    } else {
        stmt->kind = Stmt::Kind::ForEach;
        stmt->value = std::move(iterable);
    }
    stmt->body = parseBlock();
    return stmt;
}

StmtPtr Parser::parseReturn() {
    auto stmt = std::make_unique<Stmt>();
    stmt->kind = Stmt::Kind::Return;
    stmt->line = previous().line;
    if (!check(TokenType::RBrace) && !check(TokenType::Semicolon) && !check(TokenType::End)) {
        stmt->value = parseExpression();
    }
    optionalSemicolon();
    return stmt;
}

ExprPtr Parser::makeExpr(Expr::Kind kind, int line) {
    auto expr = std::make_unique<Expr>();
    expr->kind = kind;
    expr->line = line;
    return expr;
}

int Parser::precedenceOf(const Token& token) const {
    if (token.type == TokenType::OrOr || (token.type == TokenType::Keyword && token.text == "or")) return 1;
    if (token.type == TokenType::AndAnd || (token.type == TokenType::Keyword && token.text == "and")) return 2;
    if (token.type == TokenType::Equal || token.type == TokenType::NotEqual) return 3;
    if (token.type == TokenType::Less || token.type == TokenType::LessEqual ||
        token.type == TokenType::Greater || token.type == TokenType::GreaterEqual) return 4;
    if (token.type == TokenType::DotDot || token.type == TokenType::DotDotLess) return 5;
    if (token.type == TokenType::Plus || token.type == TokenType::Minus) return 6;
    if (token.type == TokenType::Star || token.type == TokenType::Slash || token.type == TokenType::Percent) return 7;
    return 0;
}

ExprPtr Parser::parseExpression() {
    return parseBinary(1);
}

ExprPtr Parser::parseBinary(int minPrecedence) {
    ExprPtr left = parseUnary();
    for (;;) {
        const int precedence = precedenceOf(peek());
        if (precedence < minPrecedence) {
            break;
        }
        const Token opToken = advance();
        ExprPtr right = parseBinary(precedence + 1);
        auto expr = makeExpr(Expr::Kind::Binary, opToken.line);
        expr->text = opToken.text;
        expr->a = std::move(left);
        expr->b = std::move(right);
        left = std::move(expr);
    }
    return left;
}

ExprPtr Parser::parseUnary() {
    if (match(TokenType::Minus) || match(TokenType::Bang) ||
        (checkKeyword("not") && (advance(), true))) {
        const Token opToken = previous();
        auto expr = makeExpr(Expr::Kind::Unary, opToken.line);
        expr->text = opToken.text;
        expr->a = parseUnary();
        return expr;
    }
    return parsePostfix();
}

ExprPtr Parser::parsePostfix() {
    ExprPtr expr = parsePrimary();
    for (;;) {
        if (match(TokenType::LParen)) {
            auto call = makeExpr(Expr::Kind::Call, expr->line);
            call->a = std::move(expr);
            if (!check(TokenType::RParen)) {
                do {
                    call->list.push_back(parseExpression());
                } while (match(TokenType::Comma));
            }
            expect(TokenType::RParen, "expected ')' after call arguments");
            expr = std::move(call);
        } else if (match(TokenType::LBracket)) {
            auto index = makeExpr(Expr::Kind::Index, expr->line);
            index->a = std::move(expr);
            index->b = parseExpression();
            expect(TokenType::RBracket, "expected ']' after index");
            expr = std::move(index);
        } else if (match(TokenType::Dot)) {
            if (!check(TokenType::Identifier) && !check(TokenType::Keyword)) {
                errorAt(peek(), "expected member name after '.', got " +
                                    std::string(tokenTypeName(peek().type)));
            }
            const Token& memberToken = advance();
            auto member = makeExpr(Expr::Kind::Member, memberToken.line);
            member->text = memberToken.text;
            member->a = std::move(expr);
            expr = std::move(member);
        } else {
            break;
        }
    }
    return expr;
}

ExprPtr Parser::parsePrimary() {
    if (match(TokenType::Number)) {
        auto expr = makeExpr(Expr::Kind::Number, previous().line);
        expr->number = previous().number;
        return expr;
    }
    if (match(TokenType::String)) {
        auto expr = makeExpr(Expr::Kind::String, previous().line);
        expr->text = previous().text;
        return expr;
    }
    if (matchKeyword("true")) {
        auto expr = makeExpr(Expr::Kind::Bool, previous().line);
        expr->boolean = true;
        return expr;
    }
    if (matchKeyword("false")) {
        auto expr = makeExpr(Expr::Kind::Bool, previous().line);
        expr->boolean = false;
        return expr;
    }
    if (matchKeyword("nil")) {
        return makeExpr(Expr::Kind::Nil, previous().line);
    }
    if (match(TokenType::Identifier)) {
        auto expr = makeExpr(Expr::Kind::Ident, previous().line);
        expr->text = previous().text;
        return expr;
    }
    if (match(TokenType::LParen)) {
        ExprPtr expr = parseExpression();
        expect(TokenType::RParen, "expected ')' after expression");
        return expr;
    }
    if (check(TokenType::LBracket)) {
        return parseArrayLiteral();
    }
    if (check(TokenType::LBrace)) {
        return parseObjectLiteral();
    }
    errorAt(peek(), "expected an expression, got " + std::string(tokenTypeName(peek().type)));
}

ExprPtr Parser::parseArrayLiteral() {
    const Token& start = peek();
    expect(TokenType::LBracket, "expected '['");
    auto expr = makeExpr(Expr::Kind::Array, start.line);
    if (!check(TokenType::RBracket)) {
        do {
            expr->list.push_back(parseExpression());
        } while (match(TokenType::Comma));
    }
    expect(TokenType::RBracket, "expected ']' after array literal");
    return expr;
}

ExprPtr Parser::parseObjectLiteral() {
    const Token& start = peek();
    expect(TokenType::LBrace, "expected '{'");
    auto expr = makeExpr(Expr::Kind::Object, start.line);
    while (!check(TokenType::RBrace) && !check(TokenType::End)) {
        const std::string key = parseFieldKey();
        if (!match(TokenType::Colon)) {
            expect(TokenType::Assign, "expected ':' after object key '" + key + "'");
        }
        expr->fields.emplace_back(key, parseExpression());
        optionalSemicolon();
        match(TokenType::Comma);
    }
    expect(TokenType::RBrace, "expected '}' after object literal");
    return expr;
}

} // namespace aethryn
