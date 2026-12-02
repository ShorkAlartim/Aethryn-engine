#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace aethryn {

struct Expr;
using ExprPtr = std::unique_ptr<Expr>;

struct Expr {
    enum class Kind {
        Number,
        String,
        Bool,
        Nil,
        Ident,
        Array,
        Object,
        Unary,
        Binary,
        Call,
        Member,
        Index,
    };

    Kind kind = Kind::Nil;
    int line = 0;

    double number = 0.0;
    bool boolean = false;
    std::string text; // identifier, string value, operator, member name

    ExprPtr a;
    ExprPtr b;
    std::vector<ExprPtr> list; // array items / call arguments
    std::vector<std::pair<std::string, ExprPtr>> fields; // object literal
};

struct Stmt;
using StmtPtr = std::unique_ptr<Stmt>;

struct Stmt {
    enum class Kind {
        Let,
        Var,
        Assign,
        Expr,
        If,
        While,
        ForRange,
        ForEach,
        Return,
        Break,
        Continue,
        Block,
    };

    Kind kind = Kind::Expr;
    int line = 0;

    std::string name;
    std::string op;

    ExprPtr target;
    ExprPtr value;
    ExprPtr cond;
    ExprPtr from;
    ExprPtr to;
    bool inclusive = true;

    std::vector<StmtPtr> body;
    std::vector<StmtPtr> otherwise;
};

struct ComponentInit {
    std::string type;
    int line = 0;
    std::map<std::string, ExprPtr> fields;
};

struct EntityDecl {
    std::string name;
    int line = 0;
    std::vector<ComponentInit> components;
};

struct ComponentDecl {
    std::string name;
    int line = 0;
    std::map<std::string, ExprPtr> fields;
};

struct PrefabDecl {
    std::string name;
    int line = 0;
    std::vector<ComponentInit> components;
};

struct SceneDecl {
    std::string name;
    int line = 0;
    bool hasCamera = false;
    ComponentInit camera;
    bool hasLight = false;
    ComponentInit light;
    std::vector<EntityDecl> entities;
};

struct FunctionDecl {
    std::string name;
    int line = 0;
    std::vector<std::string> params;
    std::vector<StmtPtr> body;
};

struct HandlerDecl {
    std::string kind;
    std::string filter;
    int line = 0;
    std::vector<std::string> params;
    std::vector<StmtPtr> body;
};

struct ConfigDecl {
    int line = 0;
    std::map<std::string, ExprPtr> fields;
};

struct Program {
    std::string appName;
    ConfigDecl config;
    std::map<std::string, ComponentDecl> components;
    std::map<std::string, PrefabDecl> prefabs;
    std::vector<SceneDecl> scenes;
    std::map<std::string, FunctionDecl> functions;
    std::vector<HandlerDecl> handlers;
    std::vector<StmtPtr> globals;
};

} // namespace aethryn
