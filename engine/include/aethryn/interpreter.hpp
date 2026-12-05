#pragma once

#include "aethryn/ast.hpp"
#include "aethryn/common.hpp"
#include "aethryn/errors.hpp"
#include "aethryn/input.hpp"
#include "aethryn/net.hpp"
#include "aethryn/value.hpp"
#include "aethryn/world.hpp"

#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace aethryn {

class Physics;
class SaveManager;
class NavGrid;

class Interpreter {
public:
    Interpreter(World& world, Physics& physics, InputState& input, CameraState& camera,
                LightState& light, HudState& hud, SaveManager& saves, NavGrid& nav);

    void load(std::unique_ptr<Program> program);
    const Program* program() const { return program_.get(); }

    void setNetOptions(std::string mode, std::string peer, int port) {
        netMode_ = std::move(mode);
        netPeer_ = std::move(peer);
        netPort_ = port;
    }

    void applyConfig(Config& config);
    void loadFirstScene();
    void loadScene(const std::string& name);

    void dispatchStart();
    void dispatchUpdate(double dt);
    void dispatchKey(const std::string& key);
    void dispatchCollision(uint32_t a, uint32_t b, bool trigger);
    void dispatchCustom(const std::string& name, const std::vector<Value>& args);

    void requestQuit() { quit_ = true; }
    bool quitRequested() const { return quit_; }
    bool hadError() const { return hadError_; }
    size_t errorCount() const { return errorCount_; }

    double elapsed() const { return elapsed_; }
    double lastDelta() const { return lastDelta_; }
    int frame() const { return frame_; }

private:
    struct Binding {
        Value value;
        bool isConst = false;
    };
    using Scope = std::unordered_map<std::string, Binding>;

    World& world_;
    Physics& physics_;
    InputState& input_;
    CameraState& camera_;
    LightState& light_;
    HudState& hud_;
    SaveManager& saves_;
    NavGrid& nav_;
    Net net_;
    std::string netMode_;
    std::string netPeer_ = "127.0.0.1";
    int netPort_ = 7777;

    std::unique_ptr<Program> program_;
    std::vector<Scope> scopes_;
    std::mt19937 rng_;

    bool quit_ = false;
    bool hadError_ = false;
    size_t errorCount_ = 0;
    std::set<std::string> reportedErrors_;
    double elapsed_ = 0.0;
    double lastDelta_ = 0.0;
    int frame_ = 0;
    int callDepth_ = 0;
    int dispatchDepth_ = 0;
    long long budget_ = 0;

    void pushScope();
    void popScope();
    Binding* findBinding(const std::string& name);
    void define(const std::string& name, Value value, bool isConst, int line);
    void initializeGlobals();
    void registerComponents();

    std::map<std::string, Value> evalFields(const std::map<std::string, ExprPtr>& fields);
    void instantiateScene(const SceneDecl& scene);
    Entity* instantiatePrefab(const PrefabDecl& prefab);

    Value evalExpr(const Expr& expr);
    Value evalCall(const Expr& expr);
    Value evalMember(const Expr& expr);
    Value evalIndex(const Expr& expr);
    Value evalBinary(const Expr& expr);
    Value evalUnary(const Expr& expr);

    Value callUserFunction(const FunctionDecl& fn, const std::vector<Value>& args, int line);
    Value callBuiltin(const std::string& name, const std::vector<Value>& args, int line);
    Value callModule(const std::string& module, const std::string& method,
                     const std::vector<Value>& args, int line);
    Value callEntityMethod(Entity& entity, const std::string& method,
                           const std::vector<Value>& args, int line);
    Value callComponentMethod(Entity& entity, ComponentData& component, const std::string& method,
                              const std::vector<Value>& args, int line);

    void execStmt(const Stmt& stmt);
    void execBlock(const std::vector<StmtPtr>& body, bool createScope);
    void assignTo(const Expr& target, Value value);

    void dispatchHandlers(const std::string& kind, const std::string& filter,
                          const std::vector<Value>& args);
    void runHandler(const HandlerDecl& handler, const std::vector<Value>& args);
    void reportError(const RuntimeError& error);

    Entity& requireEntity(const Value& value, int line, const char* context);
    ComponentData& requireComponent(const Value& value, int line, const char* context);

    Value makeComponentValue(Entity& entity, ComponentData& component) const;
};

} // namespace aethryn
