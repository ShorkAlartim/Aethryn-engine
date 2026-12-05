#include "aethryn/interpreter.hpp"

#include "aethryn/errors.hpp"
#include "aethryn/nav.hpp"
#include "aethryn/physics.hpp"
#include "aethryn/save.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>

namespace aethryn {

namespace {

constexpr long long kExecutionBudget = 5000000;

struct ReturnSignal {
    Value value;
};
struct BreakSignal {};
struct ContinueSignal {};

bool isModuleName(const std::string& name) {
    return name == "input" || name == "camera" || name == "time" || name == "world" ||
           name == "physics" || name == "math" || name == "engine" || name == "hud" ||
           name == "save" || name == "nav" || name == "net" ||
           name == "menu";
}

[[noreturn]] void runtimeError(const std::string& message, int line) {
    throw RuntimeError(message, line);
}

double needNumber(const Value& value, int line, const char* context) {
    if (!value.isNumber()) {
        runtimeError(std::string(context) + " expects a number, got " + value.typeName(), line);
    }
    return value.number;
}

Vec3 needVec3(const Value& value, int line, const char* context) {
    if (!value.isVec3()) {
        runtimeError(std::string(context) + " expects a vec3, got " + value.typeName(), line);
    }
    return value.vec;
}

std::string needString(const Value& value, int line, const char* context) {
    if (!value.isString()) {
        runtimeError(std::string(context) + " expects a string, got " + value.typeName(), line);
    }
    return value.string;
}

Color needColor(const Value& value, int line, const char* context) {
    if (value.isColor()) return value.color;
    if (value.isVec3()) return Color{value.vec.x, value.vec.y, value.vec.z, 1.0f};
    runtimeError(std::string(context) + " expects a color, got " + value.typeName(), line);
}

std::string indexKey(const Value& value, int line) {
    if (value.isString()) return value.string;
    if (value.isNumber()) return value.toString();
    runtimeError("object index must be a string or number, got " + value.typeName(), line);
}

bool equalsIgnoreCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::string joinArgs(const std::vector<Value>& args) {
    std::ostringstream os;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) os << ' ';
        os << args[i].toString();
    }
    return os.str();
}

} // namespace

Interpreter::Interpreter(World& world, Physics& physics, InputState& input,
                         CameraState& camera, LightState& light, HudState& hud,
                         SaveManager& saves, NavGrid& nav)
    : world_(world), physics_(physics), input_(input), camera_(camera), light_(light),
      hud_(hud), saves_(saves), nav_(nav), rng_(std::random_device{}()) {}

void Interpreter::load(std::unique_ptr<Program> program) {
    program_ = std::move(program);
    scopes_.clear();
    scopes_.emplace_back();
    quit_ = false;
    hadError_ = false;
    errorCount_ = 0;
    reportedErrors_.clear();
    elapsed_ = 0.0;
    lastDelta_ = 0.0;
    frame_ = 0;
    callDepth_ = 0;
    dispatchDepth_ = 0;
    budget_ = kExecutionBudget;

    initializeGlobals();
    registerComponents();
}

void Interpreter::pushScope() {
    scopes_.emplace_back();
}

void Interpreter::popScope() {
    if (scopes_.size() > 1) {
        scopes_.pop_back();
    }
}

Interpreter::Binding* Interpreter::findBinding(const std::string& name) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto fit = it->find(name);
        if (fit != it->end()) {
            return &fit->second;
        }
    }
    return nullptr;
}

void Interpreter::define(const std::string& name, Value value, bool isConst, int line) {
    if (scopes_.empty()) {
        pushScope();
    }
    Scope& scope = scopes_.back();
    if (scope.find(name) != scope.end()) {
        runtimeError("variable '" + name + "' is already defined in this scope", line);
    }
    scope.emplace(name, Binding{std::move(value), isConst});
}

void Interpreter::initializeGlobals() {
    for (const auto& stmt : program_->globals) {
        if (!stmt || (stmt->kind != Stmt::Kind::Let && stmt->kind != Stmt::Kind::Var)) {
            runtimeError("only let/var/const declarations are allowed at file scope", stmt ? stmt->line : 0);
        }
        execStmt(*stmt);
    }
}

void Interpreter::registerComponents() {
    for (const auto& [name, decl] : program_->components) {
        (void)name;
        std::map<std::string, Value> defaults = evalFields(decl.fields);
        std::string error;
        if (!world_.registerTemplate(decl.name, std::move(defaults), &error)) {
            runtimeError(error, decl.line);
        }
    }
}

std::map<std::string, Value> Interpreter::evalFields(const std::map<std::string, ExprPtr>& fields) {
    std::map<std::string, Value> values;
    for (const auto& [key, expr] : fields) {
        values[key] = evalExpr(*expr);
    }
    return values;
}

void Interpreter::applyConfig(Config& config) {
    for (const auto& [key, expr] : program_->config.fields) {
        const Value value = evalExpr(*expr);
        if (key == "width") {
            config.width = static_cast<int>(needNumber(value, expr->line, "config.width"));
        } else if (key == "height") {
            config.height = static_cast<int>(needNumber(value, expr->line, "config.height"));
        } else if (key == "title") {
            config.title = needString(value, expr->line, "config.title");
        } else if (key == "vsync") {
            config.vsync = value.truthy();
        } else if (key == "resizable") {
            config.resizable = value.truthy();
        } else if (key == "escape_quits") {
            config.escapeQuits = value.truthy();
        } else if (key == "always_on_top") {
            config.alwaysOnTop = value.truthy();
        } else if (key == "show_stats") {
            config.showStats = value.truthy();
        } else if (key == "gravity") {
            config.gravity = needVec3(value, expr->line, "config.gravity");
        } else if (key == "clear_color") {
            config.clearColor = needColor(value, expr->line, "config.clear_color");
        } else if (key == "ambient") {
            config.ambient = static_cast<float>(needNumber(value, expr->line, "config.ambient"));
        } else {
            runtimeError("unknown config key '" + key + "'", expr->line);
        }
    }

    config.width = std::clamp(config.width, 320, 7680);
    config.height = std::clamp(config.height, 240, 4320);
    if (config.title == "Aethryn" && !program_->appName.empty()) {
        config.title = program_->appName;
    }
}

void Interpreter::loadFirstScene() {
    if (!program_ || program_->scenes.empty()) {
        world_.clear();
        camera_ = CameraState{};
        light_ = LightState{};
        return;
    }
    loadScene(program_->scenes.front().name);
}

void Interpreter::loadScene(const std::string& name) {
    if (!program_) {
        runtimeError("no program loaded", 0);
    }
    const SceneDecl* scene = nullptr;
    for (const auto& candidate : program_->scenes) {
        if (candidate.name == name) {
            scene = &candidate;
            break;
        }
    }
    if (!scene) {
        runtimeError("unknown scene '" + name + "'", 0);
    }
    instantiateScene(*scene);
}

void Interpreter::instantiateScene(const SceneDecl& scene) {
    world_.clear();
    physics_.reset();
    camera_ = CameraState{};
    light_ = LightState{};

    if (scene.hasCamera) {
        const auto fields = evalFields(scene.camera.fields);
        for (const auto& [key, value] : fields) {
            if (key == "position") {
                camera_.position = needVec3(value, scene.camera.line, "camera.position");
            } else if (key == "look_at" || key == "target") {
                camera_.lookAt = needVec3(value, scene.camera.line, "camera.look_at");
            } else if (key == "fov") {
                camera_.fov = static_cast<float>(needNumber(value, scene.camera.line, "camera.fov"));
            } else if (key == "near") {
                camera_.nearPlane = static_cast<float>(needNumber(value, scene.camera.line, "camera.near"));
            } else if (key == "far") {
                camera_.farPlane = static_cast<float>(needNumber(value, scene.camera.line, "camera.far"));
            } else {
                runtimeError("unknown camera field '" + key + "'", scene.camera.line);
            }
        }
    }

    if (scene.hasLight) {
        const auto fields = evalFields(scene.light.fields);
        for (const auto& [key, value] : fields) {
            if (key == "direction") {
                light_.direction = needVec3(value, scene.light.line, "light.direction");
            } else if (key == "color") {
                light_.color = needColor(value, scene.light.line, "light.color");
            } else if (key == "intensity") {
                light_.intensity = static_cast<float>(needNumber(value, scene.light.line, "light.intensity"));
            } else {
                runtimeError("unknown light field '" + key + "'", scene.light.line);
            }
        }
    }

    for (const auto& declaration : scene.entities) {
        Entity* entity = world_.create(declaration.name);
        for (const auto& component : declaration.components) {
            const auto overrides = evalFields(component.fields);
            std::string error;
            if (!world_.addComponent(*entity, component.type, overrides, &error)) {
                runtimeError(error, component.line);
            }
        }
    }
}

Entity* Interpreter::instantiatePrefab(const PrefabDecl& prefab) {
    Entity* entity = world_.create(prefab.name, prefab.name);
    for (const auto& component : prefab.components) {
        const auto overrides = evalFields(component.fields);
        std::string error;
        if (!world_.addComponent(*entity, component.type, overrides, &error)) {
            runtimeError(error, component.line);
        }
    }
    return entity;
}

Value Interpreter::evalExpr(const Expr& expr) {
    switch (expr.kind) {
        case Expr::Kind::Number: return Value::fromNumber(expr.number);
        case Expr::Kind::String: return Value::fromString(expr.text);
        case Expr::Kind::Bool: return Value::fromBool(expr.boolean);
        case Expr::Kind::Nil: return Value::nil();
        case Expr::Kind::Ident: {
            Binding* binding = findBinding(expr.text);
            if (!binding) {
                runtimeError("undefined variable '" + expr.text + "'", expr.line);
            }
            return binding->value;
        }
        case Expr::Kind::Array: {
            std::vector<Value> items;
            items.reserve(expr.list.size());
            for (const auto& item : expr.list) {
                items.push_back(evalExpr(*item));
            }
            return Value::fromArray(std::move(items));
        }
        case Expr::Kind::Object: {
            std::map<std::string, Value> fields;
            for (const auto& [key, valueExpr] : expr.fields) {
                fields[key] = evalExpr(*valueExpr);
            }
            return Value::fromObject(std::move(fields));
        }
        case Expr::Kind::Unary: return evalUnary(expr);
        case Expr::Kind::Binary: return evalBinary(expr);
        case Expr::Kind::Call: return evalCall(expr);
        case Expr::Kind::Member: return evalMember(expr);
        case Expr::Kind::Index: return evalIndex(expr);
    }
    return Value::nil();
}

Value Interpreter::evalUnary(const Expr& expr) {
    const Value value = evalExpr(*expr.a);
    if (expr.text == "-") {
        if (value.isNumber()) return Value::fromNumber(-value.number);
        if (value.isVec3()) return Value::fromVec3(-value.vec);
        runtimeError("unary '-' expects a number or vec3, got " + value.typeName(), expr.line);
    }
    if (expr.text == "+") {
        if (value.isNumber()) return value;
        if (value.isVec3()) return value;
        runtimeError("unary '+' expects a number or vec3, got " + value.typeName(), expr.line);
    }
    if (expr.text == "!" || expr.text == "not") {
        return Value::fromBool(!value.truthy());
    }
    runtimeError("unknown unary operator '" + expr.text + "'", expr.line);
}

Value Interpreter::evalBinary(const Expr& expr) {
    const std::string& op = expr.text;

    if (op == "and" || op == "&&") {
        const Value left = evalExpr(*expr.a);
        if (!left.truthy()) return Value::fromBool(false);
        return Value::fromBool(evalExpr(*expr.b).truthy());
    }
    if (op == "or" || op == "||") {
        const Value left = evalExpr(*expr.a);
        if (left.truthy()) return Value::fromBool(true);
        return Value::fromBool(evalExpr(*expr.b).truthy());
    }

    const Value a = evalExpr(*expr.a);
    const Value b = evalExpr(*expr.b);

    if (op == "==") return Value::fromBool(a.equals(b));
    if (op == "!=") return Value::fromBool(!a.equals(b));

    if (op == ".." || op == "..<") {
        if (!a.isNumber() || !b.isNumber()) {
            runtimeError("range operator expects numbers", expr.line);
        }
        const double from = a.number;
        const double to = b.number;
        const double step = from <= to ? 1.0 : -1.0;
        const bool inclusive = op == "..";
        const double span = std::fabs(to - from);
        if (span > 100000.0) {
            runtimeError("range is too large (max 100000 items)", expr.line);
        }
        std::vector<Value> items;
        if (step > 0) {
            for (double i = from; inclusive ? i <= to + 1e-9 : i < to - 1e-9; i += step) {
                items.push_back(Value::fromNumber(i));
            }
        } else {
            for (double i = from; inclusive ? i >= to - 1e-9 : i > to + 1e-9; i += step) {
                items.push_back(Value::fromNumber(i));
            }
        }
        return Value::fromArray(std::move(items));
    }

    if (op == "<" || op == "<=" || op == ">" || op == ">=") {
        if (a.isNumber() && b.isNumber()) {
            if (op == "<") return Value::fromBool(a.number < b.number);
            if (op == "<=") return Value::fromBool(a.number <= b.number);
            if (op == ">") return Value::fromBool(a.number > b.number);
            return Value::fromBool(a.number >= b.number);
        }
        if (a.isString() && b.isString()) {
            if (op == "<") return Value::fromBool(a.string < b.string);
            if (op == "<=") return Value::fromBool(a.string <= b.string);
            if (op == ">") return Value::fromBool(a.string > b.string);
            return Value::fromBool(a.string >= b.string);
        }
        runtimeError("comparison '" + op + "' expects two numbers or two strings", expr.line);
    }

    if (op == "+") {
        if (a.isNumber() && b.isNumber()) return Value::fromNumber(a.number + b.number);
        if (a.isString() || b.isString()) return Value::fromString(a.toString() + b.toString());
        if (a.isVec3() && b.isVec3()) return Value::fromVec3(a.vec + b.vec);
        if (a.isColor() && b.isColor()) {
            return Value::fromColor(Color{a.color.r + b.color.r, a.color.g + b.color.g,
                                          a.color.b + b.color.b, a.color.a + b.color.a});
        }
        runtimeError("operator '+' is not defined for " + a.typeName() + " and " + b.typeName(), expr.line);
    }
    if (op == "-") {
        if (a.isNumber() && b.isNumber()) return Value::fromNumber(a.number - b.number);
        if (a.isVec3() && b.isVec3()) return Value::fromVec3(a.vec - b.vec);
        runtimeError("operator '-' is not defined for " + a.typeName() + " and " + b.typeName(), expr.line);
    }
    if (op == "*") {
        if (a.isNumber() && b.isNumber()) return Value::fromNumber(a.number * b.number);
        if (a.isVec3() && b.isNumber()) return Value::fromVec3(a.vec * static_cast<float>(b.number));
        if (a.isNumber() && b.isVec3()) return Value::fromVec3(b.vec * static_cast<float>(a.number));
        if (a.isVec3() && b.isVec3()) return Value::fromVec3(a.vec * b.vec);
        if (a.isColor() && b.isNumber()) {
            const float s = static_cast<float>(b.number);
            return Value::fromColor(Color{a.color.r * s, a.color.g * s, a.color.b * s, a.color.a});
        }
        runtimeError("operator '*' is not defined for " + a.typeName() + " and " + b.typeName(), expr.line);
    }
    if (op == "/") {
        if (a.isNumber() && b.isNumber()) {
            if (std::fabs(b.number) < 1e-12) runtimeError("division by zero", expr.line);
            return Value::fromNumber(a.number / b.number);
        }
        if (a.isVec3() && b.isNumber()) {
            if (std::fabs(b.number) < 1e-12) runtimeError("division by zero", expr.line);
            return Value::fromVec3(a.vec / static_cast<float>(b.number));
        }
        if (a.isVec3() && b.isVec3()) {
            if (std::fabs(b.vec.x) < 1e-12 || std::fabs(b.vec.y) < 1e-12 || std::fabs(b.vec.z) < 1e-12) {
                runtimeError("division by zero in vec3", expr.line);
            }
            return Value::fromVec3(a.vec / b.vec);
        }
        runtimeError("operator '/' is not defined for " + a.typeName() + " and " + b.typeName(), expr.line);
    }
    if (op == "%") {
        if (a.isNumber() && b.isNumber()) {
            if (std::fabs(b.number) < 1e-12) runtimeError("modulo by zero", expr.line);
            return Value::fromNumber(std::fmod(a.number, b.number));
        }
        runtimeError("operator '%' expects numbers", expr.line);
    }

    runtimeError("unknown binary operator '" + op + "'", expr.line);
}

Value Interpreter::evalCall(const Expr& expr) {
    if (!expr.a) {
        runtimeError("invalid call expression", expr.line);
    }

    if (expr.a->kind == Expr::Kind::Ident) {
        const std::string& name = expr.a->text;
        std::vector<Value> args;
        args.reserve(expr.list.size());
        for (const auto& arg : expr.list) {
            args.push_back(evalExpr(*arg));
        }

        if (findBinding(name)) {
            runtimeError("'" + name + "' is a variable, not a function", expr.line);
        }
        auto fn = program_->functions.find(name);
        if (fn != program_->functions.end()) {
            return callUserFunction(fn->second, args, expr.line);
        }
        return callBuiltin(name, args, expr.line);
    }

    if (expr.a->kind == Expr::Kind::Member) {
        const Expr& baseExpr = *expr.a->a;
        const std::string& method = expr.a->text;

        std::vector<Value> args;
        args.reserve(expr.list.size());
        for (const auto& arg : expr.list) {
            args.push_back(evalExpr(*arg));
        }

        if (baseExpr.kind == Expr::Kind::Ident && isModuleName(baseExpr.text) &&
            !findBinding(baseExpr.text)) {
            return callModule(baseExpr.text, method, args, expr.line);
        }

        const Value base = evalExpr(baseExpr);
        if (base.isEntity()) {
            Entity& entity = requireEntity(base, expr.line, "method call");
            return callEntityMethod(entity, method, args, expr.line);
        }
        if (base.isComponent()) {
            const Value entityValue = Value::fromEntity(base.component.entity);
            Entity& entity = requireEntity(entityValue, expr.line, "method call");
            ComponentData& component = requireComponent(base, expr.line, "method call");
            return callComponentMethod(entity, component, method, args, expr.line);
        }
        runtimeError("type '" + base.typeName() + "' has no methods", expr.line);
    }

    runtimeError("expression is not callable", expr.line);
}

Value Interpreter::evalMember(const Expr& expr) {
    if (!expr.a) {
        runtimeError("invalid member expression", expr.line);
    }

    if (expr.a->kind == Expr::Kind::Ident && isModuleName(expr.a->text) &&
        !findBinding(expr.a->text)) {
        const std::string& module = expr.a->text;
        const std::string& property = expr.text;
        if (module == "input") {
            if (property == "mouse_x") return Value::fromNumber(input_.mouseX());
            if (property == "mouse_y") return Value::fromNumber(input_.mouseY());
            if (property == "mouse_dx") return Value::fromNumber(input_.mouseDX());
            if (property == "mouse_dy") return Value::fromNumber(input_.mouseDY());
        } else if (module == "time") {
            if (property == "elapsed" || property == "now") return Value::fromNumber(elapsed_);
            if (property == "delta") return Value::fromNumber(lastDelta_);
            if (property == "frame") return Value::fromNumber(frame_);
        } else if (module == "camera") {
            if (property == "position") return Value::fromVec3(camera_.position);
            if (property == "target" || property == "look_at") return Value::fromVec3(camera_.lookAt);
            if (property == "fov") return Value::fromNumber(camera_.fov);
        } else if (module == "physics") {
            if (property == "gravity") return Value::fromVec3(physics_.gravity);
        }
        runtimeError("module '" + module + "' has no property '" + property + "'", expr.line);
    }

    const Value base = evalExpr(*expr.a);
    if (base.isVec3()) {
        if (expr.text == "x") return Value::fromNumber(base.vec.x);
        if (expr.text == "y") return Value::fromNumber(base.vec.y);
        if (expr.text == "z") return Value::fromNumber(base.vec.z);
        runtimeError("vec3 has no member '" + expr.text + "'", expr.line);
    }
    if (base.isColor()) {
        if (expr.text == "r") return Value::fromNumber(base.color.r);
        if (expr.text == "g") return Value::fromNumber(base.color.g);
        if (expr.text == "b") return Value::fromNumber(base.color.b);
        if (expr.text == "a") return Value::fromNumber(base.color.a);
        runtimeError("color has no member '" + expr.text + "'", expr.line);
    }
    if (base.isEntity()) {
        Entity& entity = requireEntity(base, expr.line, "entity member");
        if (expr.text == "name") return Value::fromString(entity.name);
        if (expr.text == "id") return Value::fromNumber(static_cast<double>(entity.id));
        if (expr.text == "alive") return Value::fromBool(entity.alive);
        runtimeError("entity has no member '" + expr.text + "'", expr.line);
    }
    if (base.isComponent()) {
        ComponentData& component = requireComponent(base, expr.line, "component member");
        auto it = component.fields.find(expr.text);
        if (it == component.fields.end()) {
            runtimeError("component '" + component.type + "' has no field '" + expr.text + "'", expr.line);
        }
        return it->second;
    }
    if (base.isObject()) {
        if (!base.object) return Value::nil();
        auto it = base.object->fields.find(expr.text);
        return it == base.object->fields.end() ? Value::nil() : it->second;
    }
    if (base.isArray()) {
        if (expr.text == "length") {
            return Value::fromNumber(base.array ? static_cast<double>(base.array->items.size()) : 0.0);
        }
        runtimeError("array has no member '" + expr.text + "'", expr.line);
    }
    if (base.isString()) {
        if (expr.text == "length") return Value::fromNumber(static_cast<double>(base.string.size()));
        runtimeError("string has no member '" + expr.text + "'", expr.line);
    }
    runtimeError("cannot access member '" + expr.text + "' on " + base.typeName(), expr.line);
}

Value Interpreter::evalIndex(const Expr& expr) {
    const Value base = evalExpr(*expr.a);
    const Value indexValue = evalExpr(*expr.b);

    if (base.isArray()) {
        if (!indexValue.isNumber()) {
            runtimeError("array index must be a number", expr.line);
        }
        if (!base.array) return Value::nil();
        int index = static_cast<int>(indexValue.number);
        if (index < 0) index += static_cast<int>(base.array->items.size());
        if (index < 0 || index >= static_cast<int>(base.array->items.size())) {
            runtimeError("array index out of range", expr.line);
        }
        return base.array->items[static_cast<size_t>(index)];
    }
    if (base.isObject()) {
        if (!base.object) return Value::nil();
        const std::string key = indexKey(indexValue, expr.line);
        auto it = base.object->fields.find(key);
        return it == base.object->fields.end() ? Value::nil() : it->second;
    }
    if (base.isString()) {
        if (!indexValue.isNumber()) {
            runtimeError("string index must be a number", expr.line);
        }
        int index = static_cast<int>(indexValue.number);
        if (index < 0) index += static_cast<int>(base.string.size());
        if (index < 0 || index >= static_cast<int>(base.string.size())) {
            runtimeError("string index out of range", expr.line);
        }
        return Value::fromString(std::string(1, base.string[static_cast<size_t>(index)]));
    }
    if (base.isVec3()) {
        if (!indexValue.isNumber()) {
            runtimeError("vec3 index must be a number", expr.line);
        }
        const int index = static_cast<int>(indexValue.number);
        if (index == 0) return Value::fromNumber(base.vec.x);
        if (index == 1) return Value::fromNumber(base.vec.y);
        if (index == 2) return Value::fromNumber(base.vec.z);
        runtimeError("vec3 index out of range", expr.line);
    }
    runtimeError("type '" + base.typeName() + "' cannot be indexed", expr.line);
}

Value Interpreter::callUserFunction(const FunctionDecl& fn, const std::vector<Value>& args, int line) {
    if (callDepth_ >= 256) {
        runtimeError("maximum function call depth exceeded (possible infinite recursion)", line);
    }
    pushScope();
    for (size_t i = 0; i < fn.params.size(); ++i) {
        define(fn.params[i], i < args.size() ? args[i] : Value::nil(), false, line);
    }
    ++callDepth_;

    Value result = Value::nil();
    try {
        execBlock(fn.body, false);
    } catch (ReturnSignal& signal) {
        result = std::move(signal.value);
    } catch (...) {
        --callDepth_;
        popScope();
        throw;
    }
    --callDepth_;
    popScope();
    return result;
}

Value Interpreter::callBuiltin(const std::string& name, const std::vector<Value>& args, int line) {
    auto requireArg = [&](size_t index, const char* context) -> const Value& {
        if (index >= args.size()) {
            runtimeError(std::string(context) + " expects more arguments", line);
        }
        return args[index];
    };

    if (name == "print") {
        std::cout << joinArgs(args) << std::endl;
        return Value::nil();
    }
    if (name == "vec3") {
        if (args.empty()) return Value::fromVec3({0.0f, 0.0f, 0.0f});
        if (args.size() == 1) {
            if (args[0].isNumber()) {
                const float v = static_cast<float>(args[0].number);
                return Value::fromVec3({v, v, v});
            }
            if (args[0].isVec3()) return args[0];
        }
        if (args.size() == 3) {
            return Value::fromVec3({static_cast<float>(needNumber(args[0], line, "vec3")),
                                    static_cast<float>(needNumber(args[1], line, "vec3")),
                                    static_cast<float>(needNumber(args[2], line, "vec3"))});
        }
        runtimeError("vec3 expects 0, 1 or 3 arguments", line);
    }
    if (name == "rgb" || name == "rgba") {
        const size_t needed = name == "rgb" ? 3 : 4;
        if (args.size() != needed) {
            runtimeError(name + " expects " + std::to_string(needed) + " arguments", line);
        }
        return Value::fromColor(Color{
            static_cast<float>(needNumber(args[0], line, name.c_str())),
            static_cast<float>(needNumber(args[1], line, name.c_str())),
            static_cast<float>(needNumber(args[2], line, name.c_str())),
            name == "rgba" ? static_cast<float>(needNumber(args[3], line, "rgba")) : 1.0f});
    }
    if (name == "find") {
        const std::string entityName = needString(requireArg(0, "find"), line, "find");
        Entity* entity = world_.find(entityName);
        return entity ? Value::fromEntity(entity->id) : Value::nil();
    }
    if (name == "find_all") {
        const std::string entityName = needString(requireArg(0, "find_all"), line, "find_all");
        std::vector<Value> result;
        for (Entity* entity : world_.findAll(entityName)) {
            result.push_back(Value::fromEntity(entity->id));
        }
        return Value::fromArray(std::move(result));
    }
    if (name == "spawn") {
        const std::string prefabName = needString(requireArg(0, "spawn"), line, "spawn");
        auto it = program_->prefabs.find(prefabName);
        if (it == program_->prefabs.end()) {
            runtimeError("unknown prefab '" + prefabName + "'", line);
        }
        Entity* entity = instantiatePrefab(it->second);
        return Value::fromEntity(entity->id);
    }
    if (name == "despawn") {
        Entity& entity = requireEntity(requireArg(0, "despawn"), line, "despawn");
        world_.destroy(entity.id);
        return Value::nil();
    }
    if (name == "load_scene") {
        loadScene(needString(requireArg(0, "load_scene"), line, "load_scene"));
        return Value::fromBool(true);
    }
    if (name == "quit") {
        quit_ = true;
        return Value::nil();
    }
    if (name == "emit") {
        const std::string eventName = needString(requireArg(0, "emit"), line, "emit");
        std::vector<Value> eventArgs(args.begin() + 1, args.end());
        dispatchCustom(eventName, eventArgs);
        return Value::nil();
    }
    if (name == "assert") {
        const bool condition = requireArg(0, "assert").truthy();
        if (!condition) {
            std::string message = "assertion failed";
            if (args.size() > 1) message += ": " + args[1].toString();
            runtimeError(message, line);
        }
        return Value::nil();
    }
    if (name == "random") {
        if (args.empty()) {
            std::uniform_real_distribution<double> dist(0.0, 1.0);
            return Value::fromNumber(dist(rng_));
        }
        double minValue = args.size() == 1 ? 0.0 : needNumber(args[0], line, "random");
        double maxValue = args.size() == 1 ? needNumber(args[0], line, "random")
                                           : needNumber(args[1], line, "random");
        if (maxValue < minValue) std::swap(minValue, maxValue);
        std::uniform_real_distribution<double> dist(minValue, maxValue);
        return Value::fromNumber(dist(rng_));
    }

    if (name == "sin" || name == "cos" || name == "tan" || name == "sqrt" ||
        name == "abs" || name == "floor" || name == "ceil" || name == "round" ||
        name == "sign" || name == "radians" || name == "degrees") {
        const double v = needNumber(requireArg(0, name.c_str()), line, name.c_str());
        if (name == "sin") return Value::fromNumber(std::sin(v));
        if (name == "cos") return Value::fromNumber(std::cos(v));
        if (name == "tan") return Value::fromNumber(std::tan(v));
        if (name == "sqrt") {
            if (v < 0.0) runtimeError("sqrt of a negative number", line);
            return Value::fromNumber(std::sqrt(v));
        }
        if (name == "abs") return Value::fromNumber(std::fabs(v));
        if (name == "floor") return Value::fromNumber(std::floor(v));
        if (name == "ceil") return Value::fromNumber(std::ceil(v));
        if (name == "round") return Value::fromNumber(std::round(v));
        if (name == "sign") return Value::fromNumber(v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0));
        if (name == "radians") return Value::fromNumber(radians(static_cast<float>(v)));
        return Value::fromNumber(degrees(static_cast<float>(v)));
    }
    if (name == "pow" || name == "atan2" || name == "min" || name == "max") {
        const double a = needNumber(requireArg(0, name.c_str()), line, name.c_str());
        const double b = needNumber(requireArg(1, name.c_str()), line, name.c_str());
        if (name == "pow") return Value::fromNumber(std::pow(a, b));
        if (name == "atan2") return Value::fromNumber(std::atan2(a, b));
        if (name == "min") return Value::fromNumber(std::min(a, b));
        return Value::fromNumber(std::max(a, b));
    }
    if (name == "lerp") {
        const Value a = requireArg(0, "lerp");
        const Value b = requireArg(1, "lerp");
        const double t = needNumber(requireArg(2, "lerp"), line, "lerp");
        if (a.isNumber() && b.isNumber()) {
            return Value::fromNumber(a.number + (b.number - a.number) * t);
        }
        if (a.isVec3() && b.isVec3()) {
            return Value::fromVec3(lerp(a.vec, b.vec, static_cast<float>(t)));
        }
        runtimeError("lerp expects two numbers or two vec3 values", line);
    }
    if (name == "clamp") {
        const double v = needNumber(requireArg(0, "clamp"), line, "clamp");
        const double lo = needNumber(requireArg(1, "clamp"), line, "clamp");
        const double hi = needNumber(requireArg(2, "clamp"), line, "clamp");
        return Value::fromNumber(std::max(lo, std::min(hi, v)));
    }
    if (name == "length") {
        return Value::fromNumber(needVec3(requireArg(0, "length"), line, "length").length());
    }
    if (name == "normalize") {
        return Value::fromVec3(needVec3(requireArg(0, "normalize"), line, "normalize").normalized());
    }
    if (name == "dot") {
        return Value::fromNumber(dot(needVec3(requireArg(0, "dot"), line, "dot"),
                                     needVec3(requireArg(1, "dot"), line, "dot")));
    }
    if (name == "cross") {
        return Value::fromVec3(cross(needVec3(requireArg(0, "cross"), line, "cross"),
                                     needVec3(requireArg(1, "cross"), line, "cross")));
    }
    if (name == "distance") {
        return Value::fromNumber(distance(needVec3(requireArg(0, "distance"), line, "distance"),
                                          needVec3(requireArg(1, "distance"), line, "distance")));
    }
    if (name == "str") {
        return Value::fromString(requireArg(0, "str").toString());
    }
    if (name == "split") {
        const std::string text = needString(requireArg(0, "split"), line, "split");
        const std::string separator = needString(requireArg(1, "split"), line, "split");
        std::vector<Value> parts;
        if (separator.empty()) {
            parts.push_back(Value::fromString(text));
        } else {
            size_t start = 0;
            while (true) {
                const size_t next = text.find(separator, start);
                if (next == std::string::npos) {
                    parts.push_back(Value::fromString(text.substr(start)));
                    break;
                }
                parts.push_back(Value::fromString(text.substr(start, next - start)));
                start = next + separator.size();
            }
        }
        return Value::fromArray(std::move(parts));
    }
    if (name == "to_number") {
        const std::string text = needString(requireArg(0, "to_number"), line, "to_number");
        char* end = nullptr;
        const double value = std::strtod(text.c_str(), &end);
        if (end == text.c_str()) return Value::fromNumber(0.0);
        return Value::fromNumber(value);
    }
    if (name == "type_of") {
        return Value::fromString(requireArg(0, "type_of").typeName());
    }

    runtimeError("unknown function '" + name + "'", line);
}

Value Interpreter::callModule(const std::string& module, const std::string& method,
                              const std::vector<Value>& args, int line) {
    auto requireArg = [&](size_t index, const char* context) -> const Value& {
        if (index >= args.size()) {
            runtimeError(std::string(context) + " expects more arguments", line);
        }
        return args[index];
    };

    if (module == "math") {
        static const std::set<std::string> mathFunctions = {
            "sin", "cos", "tan", "sqrt", "abs", "floor", "ceil", "round", "sign",
            "radians", "degrees", "pow", "atan2", "min", "max", "lerp", "clamp",
            "length", "normalize", "dot", "cross", "distance", "random",
        };
        if (mathFunctions.find(method) == mathFunctions.end()) {
            runtimeError("math module has no method '" + method + "'", line);
        }
        return callBuiltin(method, args, line);
    }

    if (module == "input") {
        if (method == "mouse_x") return Value::fromNumber(input_.mouseX());
        if (method == "mouse_y") return Value::fromNumber(input_.mouseY());
        if (method == "mouse_dx") return Value::fromNumber(input_.mouseDX());
        if (method == "mouse_dy") return Value::fromNumber(input_.mouseDY());

        if (method == "mouse_down" || method == "mouse_pressed") {
            const int button = InputState::mouseButtonCode(needString(requireArg(0, "input"), line, "input"));
            if (button == 0) runtimeError("unknown mouse button (use Left, Right or Middle)", line);
            return Value::fromBool(method == "mouse_down" ? input_.mouseDown(button) : input_.mousePressed(button));
        }
        if (method == "mouse_capture") {
            input_.requestMouseCapture(requireArg(0, "input.mouse_capture").truthy());
            return Value::nil();
        }

        if (method == "key" || method == "pressed" || method == "released") {
            const std::string keyName = needString(requireArg(0, "input"), line, "input");
            const int code = InputState::keyCode(keyName);
            if (code < 0) runtimeError("unknown key '" + keyName + "'", line);
            if (method == "key") return Value::fromBool(input_.down(code));
            if (method == "pressed") return Value::fromBool(input_.pressed(code));
            return Value::fromBool(input_.released(code));
        }
        runtimeError("input module has no method '" + method + "'", line);
    }

    if (module == "camera") {
        if (method == "look_at") {
            camera_.lookAt = needVec3(requireArg(0, "camera.look_at"), line, "camera.look_at");
            return Value::nil();
        }
        if (method == "move_to" || method == "set_position") {
            camera_.position = needVec3(requireArg(0, "camera.move_to"), line, "camera.move_to");
            return Value::nil();
        }
        if (method == "move") {
            camera_.position += needVec3(requireArg(0, "camera.move"), line, "camera.move");
            return Value::nil();
        }
        if (method == "set_fov") {
            camera_.fov = static_cast<float>(needNumber(requireArg(0, "camera.set_fov"), line, "camera.set_fov"));
            return Value::nil();
        }
        if (method == "orbit") {
            const Vec3 center = needVec3(requireArg(0, "camera.orbit"), line, "camera.orbit");
            const double angle = needNumber(requireArg(1, "camera.orbit"), line, "camera.orbit");
            const double radius = needNumber(requireArg(2, "camera.orbit"), line, "camera.orbit");
            const double height = needNumber(requireArg(3, "camera.orbit"), line, "camera.orbit");
            const float rad = radians(static_cast<float>(angle));
            camera_.position = Vec3{center.x + std::sin(rad) * static_cast<float>(radius),
                                    center.y + static_cast<float>(height),
                                    center.z + std::cos(rad) * static_cast<float>(radius)};
            camera_.lookAt = center;
            return Value::nil();
        }
        if (method == "position") return Value::fromVec3(camera_.position);
        if (method == "target" || method == "look_at_point") return Value::fromVec3(camera_.lookAt);
        if (method == "fov") return Value::fromNumber(camera_.fov);
        runtimeError("camera module has no method '" + method + "'", line);
    }

    if (module == "time") {
        if (method == "now" || method == "elapsed") return Value::fromNumber(elapsed_);
        if (method == "delta") return Value::fromNumber(lastDelta_);
        if (method == "frame") return Value::fromNumber(frame_);
        runtimeError("time module has no method '" + method + "'", line);
    }

    if (module == "world") {
        if (method == "find") return callBuiltin("find", args, line);
        if (method == "find_all") return callBuiltin("find_all", args, line);
        if (method == "spawn") return callBuiltin("spawn", args, line);
        if (method == "despawn") return callBuiltin("despawn", args, line);
        if (method == "load_scene") return callBuiltin("load_scene", args, line);
        if (method == "count") {
            return Value::fromNumber(static_cast<double>(world_.findAll(
                needString(requireArg(0, "world.count"), line, "world.count")).size()));
        }
        if (method == "clear") {
            world_.clear();
            physics_.reset();
            return Value::nil();
        }
        runtimeError("world module has no method '" + method + "'", line);
    }

    if (module == "physics") {
        if (method == "gravity") return Value::fromVec3(physics_.gravity);
        if (method == "set_gravity") {
            physics_.gravity = needVec3(requireArg(0, "physics.set_gravity"), line, "physics.set_gravity");
            return Value::nil();
        }
        if (method == "raycast") {
            const Vec3 origin = needVec3(requireArg(0, "physics.raycast"), line, "physics.raycast");
            const Vec3 direction = needVec3(requireArg(1, "physics.raycast"), line, "physics.raycast");
            const float maxDistance = args.size() > 2
                ? static_cast<float>(needNumber(args[2], line, "physics.raycast"))
                : 1000.0f;
            uint32_t ignore = 0;
            if (args.size() > 3 && !args[3].isNil()) {
                ignore = requireEntity(args[3], line, "physics.raycast").id;
            }
            RayHit hit;
            physics_.raycast(world_, origin, direction, maxDistance, ignore, hit);
            std::map<std::string, Value> result;
            result["hit"] = Value::fromBool(hit.hit);
            result["entity"] = hit.hit ? Value::fromEntity(hit.entity) : Value::nil();
            result["point"] = Value::fromVec3(hit.point);
            result["normal"] = Value::fromVec3(hit.normal);
            result["distance"] = Value::fromNumber(hit.distance);
            return Value::fromObject(std::move(result));
        }
        runtimeError("physics module has no method '" + method + "'", line);
    }

    if (module == "nav") {
        if (method == "build") {
            const Vec3 origin = needVec3(requireArg(0, "nav.build"), line, "nav.build");
            const Vec3 size = needVec3(requireArg(1, "nav.build"), line, "nav.build");
            const float cellSize = static_cast<float>(needNumber(requireArg(2, "nav.build"), line, "nav.build"));
            const float agentRadius = static_cast<float>(needNumber(requireArg(3, "nav.build"), line, "nav.build"));
            const float maxJump = static_cast<float>(needNumber(requireArg(4, "nav.build"), line, "nav.build"));
            return Value::fromBool(nav_.build(world_, origin, size, cellSize, agentRadius, maxJump));
        }
        if (method == "path") {
            const Vec3 from = needVec3(requireArg(0, "nav.path"), line, "nav.path");
            const Vec3 to = needVec3(requireArg(1, "nav.path"), line, "nav.path");
            const std::vector<NavPoint> path = nav_.findPath(from, to);
            std::vector<Value> points;
            points.reserve(path.size());
            for (const NavPoint& point : path) {
                std::map<std::string, Value> item;
                item["pos"] = Value::fromVec3(point.position);
                item["jump"] = Value::fromBool(point.jump);
                points.push_back(Value::fromObject(std::move(item)));
            }
            return Value::fromArray(std::move(points));
        }
        if (method == "ready") return Value::fromBool(nav_.ready());
        if (method == "blocked") {
            return Value::fromBool(nav_.isBlocked(needVec3(requireArg(0, "nav.blocked"), line, "nav.blocked")));
        }
        if (method == "jumpable") {
            return Value::fromBool(nav_.isJumpable(needVec3(requireArg(0, "nav.jumpable"), line, "nav.jumpable")));
        }
        if (method == "cell_size") return Value::fromNumber(nav_.cellSize());
        if (method == "clear") {
            nav_.clear();
            return Value::nil();
        }
        runtimeError("nav module has no method '" + method + "'", line);
    }

    if (module == "save") {
        if (method == "write") {
            const std::string slot = needString(requireArg(0, "save.write"), line, "save.write");
            const std::string key = needString(requireArg(1, "save.write"), line, "save.write");
            const Value& value = requireArg(2, "save.write");
            if (!saves_.write(slot, key, value)) {
                runtimeError(saves_.lastError().empty() ? "save write failed" : saves_.lastError(), line);
            }
            return Value::nil();
        }
        if (method == "read") {
            const std::string slot = needString(requireArg(0, "save.read"), line, "save.read");
            const std::string key = needString(requireArg(1, "save.read"), line, "save.read");
            Value value;
            if (saves_.read(slot, key, value)) return value;
            if (!saves_.lastError().empty()) runtimeError(saves_.lastError(), line);
            return args.size() > 2 ? args[2] : Value::nil();
        }
        if (method == "has") {
            return Value::fromBool(saves_.has(
                needString(requireArg(0, "save.has"), line, "save.has"),
                needString(requireArg(1, "save.has"), line, "save.has")));
        }
        if (method == "exists") {
            return Value::fromBool(saves_.exists(
                needString(requireArg(0, "save.exists"), line, "save.exists")));
        }
        if (method == "erase") {
            if (!saves_.erase(
                    needString(requireArg(0, "save.erase"), line, "save.erase"),
                    needString(requireArg(1, "save.erase"), line, "save.erase"))) {
                runtimeError(saves_.lastError().empty() ? "save erase failed" : saves_.lastError(), line);
            }
            return Value::nil();
        }
        if (method == "clear") {
            if (!saves_.clear(needString(requireArg(0, "save.clear"), line, "save.clear"))) {
                runtimeError(saves_.lastError().empty() ? "save clear failed" : saves_.lastError(), line);
            }
            return Value::nil();
        }
        if (method == "path") {
            return Value::fromString(saves_.pathFor(
                needString(requireArg(0, "save.path"), line, "save.path")));
        }
        runtimeError("save module has no method '" + method + "'", line);
    }

    if (module == "menu") {
        if (method == "open") {
            hud_.menu.visible = true;
            if (args.size() > 0 && args[0].isString()) hud_.menu.server = args[0].string;
            if (args.size() > 1) hud_.menu.port = static_cast<int>(needNumber(args[1], line, "menu.open"));
            hud_.menu.focus = 0;
            hud_.menu.connectRequested = false;
            hud_.menu.resumeRequested = false;
            hud_.menu.status.clear();
            return Value::nil();
        }
        if (method == "close") {
            hud_.menu.visible = false;
            hud_.menu.connectRequested = false;
            hud_.menu.resumeRequested = false;
            return Value::nil();
        }
        if (method == "visible") return Value::fromBool(hud_.menu.visible);
        if (method == "server") return Value::fromString(hud_.menu.server);
        if (method == "port") return Value::fromNumber(static_cast<double>(hud_.menu.port));
        if (method == "set_server") {
            hud_.menu.server = needString(requireArg(0, "menu.set_server"), line, "menu.set_server");
            return Value::nil();
        }
        if (method == "set_port") {
            hud_.menu.port = static_cast<int>(needNumber(requireArg(0, "menu.set_port"), line, "menu.set_port"));
            return Value::nil();
        }
        if (method == "status") {
            hud_.menu.status = needString(requireArg(0, "menu.status"), line, "menu.status");
            return Value::nil();
        }
        if (method == "connect_requested") return Value::fromBool(hud_.menu.connectRequested);
        if (method == "resume_requested") return Value::fromBool(hud_.menu.resumeRequested);
        if (method == "clear_actions") {
            hud_.menu.connectRequested = false;
            hud_.menu.resumeRequested = false;
            return Value::nil();
        }
        runtimeError("menu module has no method '" + method + "'", line);
    }

    if (module == "net") {
        if (method == "host") {
            const int port = args.empty() ? netPort_ : static_cast<int>(needNumber(args[0], line, "net.host"));
            std::string error;
            if (!net_.host(static_cast<uint16_t>(std::clamp(port, 1, 65535)), error)) {
                return Value::fromBool(false);
            }
            return Value::fromBool(true);
        }
        if (method == "join") {
            const std::string address = args.empty() ? netPeer_ : needString(args[0], line, "net.join");
            const int port = args.size() < 2 ? netPort_ : static_cast<int>(needNumber(args[1], line, "net.join"));
            std::string error;
            if (!net_.join(address, static_cast<uint16_t>(std::clamp(port, 1, 65535)), error)) {
                return Value::fromBool(false);
            }
            return Value::fromBool(true);
        }
        if (method == "send") {
            return Value::fromBool(net_.send(needString(requireArg(0, "net.send"), line, "net.send")));
        }
        if (method == "poll") return Value::fromString(net_.poll());
        if (method == "connected") return Value::fromBool(net_.connected());
        if (method == "started") return Value::fromBool(net_.started());
        if (method == "role") return Value::fromString(net_.role());
        if (method == "peer") return Value::fromString(net_.peer());
        if (method == "error") return Value::fromString(net_.lastError());
        if (method == "close") {
            net_.close();
            return Value::nil();
        }
        runtimeError("net module has no method '" + method + "'", line);
    }

    if (module == "engine") {
        if (method == "quit") {
            quit_ = true;
            return Value::nil();
        }
        if (method == "net_mode") return Value::fromString(netMode_);
        if (method == "net_peer") return Value::fromString(netPeer_);
        if (method == "net_port") return Value::fromNumber(static_cast<double>(netPort_));
        runtimeError("engine module has no method '" + method + "'", line);
    }

    if (module == "hud") {
        if (method == "show") {
            hud_.visible = requireArg(0, "hud.show").truthy();
            return Value::nil();
        }
        if (method == "crosshair") {
            hud_.crosshair = requireArg(0, "hud.crosshair").truthy();
            return Value::nil();
        }
        if (method == "health") {
            hud_.health = static_cast<float>(needNumber(requireArg(0, "hud.health"), line, "hud.health"));
            hud_.healthMax = static_cast<float>(needNumber(requireArg(1, "hud.health"), line, "hud.health"));
            return Value::nil();
        }
        if (method == "ammo") {
            hud_.ammo = static_cast<int>(needNumber(requireArg(0, "hud.ammo"), line, "hud.ammo"));
            hud_.ammoReserve = static_cast<int>(needNumber(requireArg(1, "hud.ammo"), line, "hud.ammo"));
            return Value::nil();
        }
        if (method == "score") {
            hud_.score = static_cast<int>(needNumber(requireArg(0, "hud.score"), line, "hud.score"));
            return Value::nil();
        }
        if (method == "wave") {
            hud_.wave = static_cast<int>(needNumber(requireArg(0, "hud.wave"), line, "hud.wave"));
            return Value::nil();
        }
        if (method == "message") {
            hud_.message = needString(requireArg(0, "hud.message"), line, "hud.message");
            return Value::nil();
        }
        if (method == "hitmarker") {
            hud_.hitMarker = static_cast<float>(needNumber(requireArg(0, "hud.hitmarker"), line, "hud.hitmarker"));
            return Value::nil();
        }
        runtimeError("hud module has no method '" + method + "'", line);
    }

    runtimeError("unknown module '" + module + "'", line);
}

Value Interpreter::callEntityMethod(Entity& entity, const std::string& method,
                                    const std::vector<Value>& args, int line) {
    auto requireArg = [&](size_t index, const char* context) -> const Value& {
        if (index >= args.size()) {
            runtimeError(std::string(context) + " expects more arguments", line);
        }
        return args[index];
    };

    if (method == "get") {
        const std::string type = needString(requireArg(0, "entity.get"), line, "entity.get");
        ComponentData* component = world_.getComponent(entity, type);
        return component ? makeComponentValue(entity, *component) : Value::nil();
    }
    if (method == "has") {
        const std::string type = needString(requireArg(0, "entity.has"), line, "entity.has");
        return Value::fromBool(world_.getComponent(entity, type) != nullptr);
    }
    if (method == "add") {
        const std::string type = needString(requireArg(0, "entity.add"), line, "entity.add");
        std::string error;
        ComponentData* component = world_.addComponent(entity, type, {}, &error);
        if (!component) runtimeError(error, line);
        return makeComponentValue(entity, *component);
    }
    if (method == "remove") {
        const std::string type = needString(requireArg(0, "entity.remove"), line, "entity.remove");
        return Value::fromBool(world_.removeComponent(entity, type));
    }
    if (method == "destroy") {
        world_.destroy(entity.id);
        return Value::nil();
    }
    if (method == "set_name") {
        entity.name = needString(requireArg(0, "entity.set_name"), line, "entity.set_name");
        return Value::nil();
    }
    runtimeError("entity has no method '" + method + "'", line);
}

Value Interpreter::callComponentMethod(Entity& entity, ComponentData& component,
                                       const std::string& method,
                                       const std::vector<Value>& args, int line) {
    auto requireArg = [&](size_t index, const char* context) -> const Value& {
        if (index >= args.size()) {
            runtimeError(std::string(context) + " expects more arguments", line);
        }
        return args[index];
    };

    if (component.type == "Rigidbody") {
        auto velocityIt = component.fields.find("velocity");
        Vec3 velocity = velocityIt != component.fields.end() && velocityIt->second.isVec3()
            ? velocityIt->second.vec : Vec3{};
        const double mass = std::max(0.0001, getNumberField(entity, "Rigidbody", "mass", 1.0));

        if (method == "apply_impulse") {
            const Vec3 impulse = needVec3(requireArg(0, "Rigidbody.apply_impulse"), line, "Rigidbody.apply_impulse");
            velocity += impulse / static_cast<float>(mass);
            component.fields["velocity"] = Value::fromVec3(velocity);
            return Value::nil();
        }
        if (method == "apply_force") {
            const Vec3 force = needVec3(requireArg(0, "Rigidbody.apply_force"), line, "Rigidbody.apply_force");
            const double dt = lastDelta_ > 0.0 ? lastDelta_ : (1.0 / 60.0);
            velocity += force * static_cast<float>(dt / mass);
            component.fields["velocity"] = Value::fromVec3(velocity);
            return Value::nil();
        }
        if (method == "set_velocity") {
            component.fields["velocity"] = Value::fromVec3(
                needVec3(requireArg(0, "Rigidbody.set_velocity"), line, "Rigidbody.set_velocity"));
            return Value::nil();
        }
        if (method == "velocity") return Value::fromVec3(velocity);
        if (method == "stop") {
            component.fields["velocity"] = Value::fromVec3({0.0f, 0.0f, 0.0f});
            return Value::nil();
        }
    }

    if (component.type == "Transform") {
        auto positionIt = component.fields.find("position");
        Vec3 position = positionIt != component.fields.end() && positionIt->second.isVec3()
            ? positionIt->second.vec : Vec3{};
        auto rotationIt = component.fields.find("rotation");
        Vec3 rotation = rotationIt != component.fields.end() && rotationIt->second.isVec3()
            ? rotationIt->second.vec : Vec3{};

        if (method == "translate") {
            position += needVec3(requireArg(0, "Transform.translate"), line, "Transform.translate");
            component.fields["position"] = Value::fromVec3(position);
            return Value::nil();
        }
        if (method == "rotate") {
            rotation += needVec3(requireArg(0, "Transform.rotate"), line, "Transform.rotate");
            component.fields["rotation"] = Value::fromVec3(rotation);
            return Value::nil();
        }
        if (method == "look_at") {
            const Vec3 target = needVec3(requireArg(0, "Transform.look_at"), line, "Transform.look_at");
            const Vec3 dir = (target - position).normalized();
            const float yaw = std::atan2(dir.x, dir.z);
            const float pitch = -std::asin(std::clamp(dir.y, -1.0f, 1.0f));
            component.fields["rotation"] = Value::fromVec3({degrees(pitch), degrees(yaw), 0.0f});
            return Value::nil();
        }
        if (method == "position") return Value::fromVec3(position);
        if (method == "rotation") return Value::fromVec3(rotation);
    }

    if (component.type == "Mesh") {
        if (method == "set_color") {
            component.fields["color"] = Value::fromColor(
                needColor(requireArg(0, "Mesh.set_color"), line, "Mesh.set_color"));
            return Value::nil();
        }
    }

    if (component.type == "Collider") {
        if (method == "shape") {
            return Value::fromString(getStringField(entity, "Collider", "shape", "box"));
        }
    }

    runtimeError("component '" + component.type + "' has no method '" + method + "'", line);
}

void Interpreter::execStmt(const Stmt& stmt) {
    --budget_;
    if (budget_ < 0) {
        runtimeError("execution limit exceeded (possible infinite loop)", stmt.line);
    }

    switch (stmt.kind) {
        case Stmt::Kind::Let:
        case Stmt::Kind::Var: {
            Value value = stmt.value ? evalExpr(*stmt.value) : Value::nil();
            define(stmt.name, std::move(value), stmt.kind == Stmt::Kind::Let, stmt.line);
            return;
        }
        case Stmt::Kind::Assign: {
            Value value;
            if (stmt.op == "=") {
                value = evalExpr(*stmt.value);
            } else {
                const Value oldValue = evalExpr(*stmt.target);
                const Value rhs = evalExpr(*stmt.value);
                const char op = stmt.op[0];
                if (op == '+') {
                    if (oldValue.isNumber() && rhs.isNumber()) {
                        value = Value::fromNumber(oldValue.number + rhs.number);
                    } else if (oldValue.isVec3() && rhs.isVec3()) {
                        value = Value::fromVec3(oldValue.vec + rhs.vec);
                    } else if (oldValue.isString()) {
                        value = Value::fromString(oldValue.string + rhs.toString());
                    } else {
                        runtimeError("operator '+=' is not defined for " + oldValue.typeName() + " and " + rhs.typeName(), stmt.line);
                    }
                } else if (op == '-') {
                    if (oldValue.isNumber() && rhs.isNumber()) {
                        value = Value::fromNumber(oldValue.number - rhs.number);
                    } else if (oldValue.isVec3() && rhs.isVec3()) {
                        value = Value::fromVec3(oldValue.vec - rhs.vec);
                    } else {
                        runtimeError("operator '-=' is not defined for " + oldValue.typeName() + " and " + rhs.typeName(), stmt.line);
                    }
                } else if (op == '*') {
                    if (oldValue.isNumber() && rhs.isNumber()) {
                        value = Value::fromNumber(oldValue.number * rhs.number);
                    } else if (oldValue.isVec3() && rhs.isNumber()) {
                        value = Value::fromVec3(oldValue.vec * static_cast<float>(rhs.number));
                    } else {
                        runtimeError("operator '*=' is not defined for " + oldValue.typeName() + " and " + rhs.typeName(), stmt.line);
                    }
                } else if (op == '/') {
                    if (oldValue.isNumber() && rhs.isNumber()) {
                        if (std::fabs(rhs.number) < 1e-12) runtimeError("division by zero", stmt.line);
                        value = Value::fromNumber(oldValue.number / rhs.number);
                    } else if (oldValue.isVec3() && rhs.isNumber()) {
                        if (std::fabs(rhs.number) < 1e-12) runtimeError("division by zero", stmt.line);
                        value = Value::fromVec3(oldValue.vec / static_cast<float>(rhs.number));
                    } else {
                        runtimeError("operator '/=' is not defined for " + oldValue.typeName() + " and " + rhs.typeName(), stmt.line);
                    }
                } else if (op == '%') {
                    if (oldValue.isNumber() && rhs.isNumber()) {
                        if (std::fabs(rhs.number) < 1e-12) runtimeError("modulo by zero", stmt.line);
                        value = Value::fromNumber(std::fmod(oldValue.number, rhs.number));
                    } else {
                        runtimeError("operator '%=' expects numbers", stmt.line);
                    }
                }
            }
            assignTo(*stmt.target, std::move(value));
            return;
        }
        case Stmt::Kind::Expr:
            if (stmt.target) evalExpr(*stmt.target);
            return;
        case Stmt::Kind::If: {
            if (evalExpr(*stmt.cond).truthy()) {
                execBlock(stmt.body, true);
            } else if (!stmt.otherwise.empty()) {
                execBlock(stmt.otherwise, true);
            }
            return;
        }
        case Stmt::Kind::While: {
            while (evalExpr(*stmt.cond).truthy()) {
                --budget_;
                if (budget_ < 0) {
                    runtimeError("execution limit exceeded (possible infinite loop)", stmt.line);
                }
                try {
                    execBlock(stmt.body, true);
                } catch (ContinueSignal&) {
                    continue;
                } catch (BreakSignal&) {
                    break;
                }
            }
            return;
        }
        case Stmt::Kind::ForRange: {
            const double from = needNumber(evalExpr(*stmt.from), stmt.line, "for range");
            const double to = needNumber(evalExpr(*stmt.to), stmt.line, "for range");
            const double step = from <= to ? 1.0 : -1.0;
            for (double i = from; stmt.inclusive ? (step > 0 ? i <= to + 1e-9 : i >= to - 1e-9)
                                                 : (step > 0 ? i < to - 1e-9 : i > to + 1e-9);
                 i += step) {
                --budget_;
                if (budget_ < 0) {
                    runtimeError("execution limit exceeded (possible infinite loop)", stmt.line);
                }
                pushScope();
                define(stmt.name, Value::fromNumber(i), false, stmt.line);
                bool stop = false;
                try {
                    execBlock(stmt.body, false);
                } catch (ContinueSignal&) {
                } catch (BreakSignal&) {
                    stop = true;
                } catch (...) {
                    popScope();
                    throw;
                }
                popScope();
                if (stop) break;
            }
            return;
        }
        case Stmt::Kind::ForEach: {
            const Value iterable = evalExpr(*stmt.value);
            if (!iterable.isArray() || !iterable.array) {
                runtimeError("for-in expects an array, got " + iterable.typeName(), stmt.line);
            }
            for (const Value& item : iterable.array->items) {
                --budget_;
                if (budget_ < 0) {
                    runtimeError("execution limit exceeded (possible infinite loop)", stmt.line);
                }
                pushScope();
                define(stmt.name, item, false, stmt.line);
                bool stop = false;
                try {
                    execBlock(stmt.body, false);
                } catch (ContinueSignal&) {
                } catch (BreakSignal&) {
                    stop = true;
                } catch (...) {
                    popScope();
                    throw;
                }
                popScope();
                if (stop) break;
            }
            return;
        }
        case Stmt::Kind::Return: {
            ReturnSignal signal;
            signal.value = stmt.value ? evalExpr(*stmt.value) : Value::nil();
            throw signal;
        }
        case Stmt::Kind::Break:
            throw BreakSignal{};
        case Stmt::Kind::Continue:
            throw ContinueSignal{};
        case Stmt::Kind::Block:
            execBlock(stmt.body, true);
            return;
    }
}

void Interpreter::execBlock(const std::vector<StmtPtr>& body, bool createScope) {
    if (createScope) pushScope();
    try {
        for (const auto& stmt : body) {
            execStmt(*stmt);
        }
    } catch (...) {
        if (createScope) popScope();
        throw;
    }
    if (createScope) popScope();
}

void Interpreter::assignTo(const Expr& target, Value value) {
    if (target.kind == Expr::Kind::Ident) {
        Binding* binding = findBinding(target.text);
        if (!binding) {
            runtimeError("cannot assign to undefined variable '" + target.text + "'", target.line);
        }
        if (binding->isConst) {
            runtimeError("cannot assign to constant '" + target.text + "'", target.line);
        }
        binding->value = std::move(value);
        return;
    }

    if (target.kind == Expr::Kind::Member) {
        Value base = evalExpr(*target.a);
        if (base.isComponent()) {
            ComponentData& component = requireComponent(base, target.line, "component assignment");
            if (component.fields.find(target.text) == component.fields.end()) {
                runtimeError("component '" + component.type + "' has no field '" + target.text + "'", target.line);
            }
            component.fields[target.text] = std::move(value);
            return;
        }
        if (base.isVec3()) {
            if (target.text == "x") base.vec.x = static_cast<float>(needNumber(value, target.line, "vec3.x"));
            else if (target.text == "y") base.vec.y = static_cast<float>(needNumber(value, target.line, "vec3.y"));
            else if (target.text == "z") base.vec.z = static_cast<float>(needNumber(value, target.line, "vec3.z"));
            else runtimeError("vec3 has no member '" + target.text + "'", target.line);
            assignTo(*target.a, base);
            return;
        }
        if (base.isColor()) {
            if (target.text == "r") base.color.r = static_cast<float>(needNumber(value, target.line, "color.r"));
            else if (target.text == "g") base.color.g = static_cast<float>(needNumber(value, target.line, "color.g"));
            else if (target.text == "b") base.color.b = static_cast<float>(needNumber(value, target.line, "color.b"));
            else if (target.text == "a") base.color.a = static_cast<float>(needNumber(value, target.line, "color.a"));
            else runtimeError("color has no member '" + target.text + "'", target.line);
            assignTo(*target.a, base);
            return;
        }
        if (base.isObject()) {
            if (!base.object) runtimeError("invalid object", target.line);
            base.object->fields[target.text] = std::move(value);
            return;
        }
        runtimeError("cannot assign member '" + target.text + "' on " + base.typeName(), target.line);
    }

    if (target.kind == Expr::Kind::Index) {
        Value base = evalExpr(*target.a);
        const Value indexValue = evalExpr(*target.b);
        if (base.isArray()) {
            if (!base.array) runtimeError("invalid array", target.line);
            if (!indexValue.isNumber()) runtimeError("array index must be a number", target.line);
            int index = static_cast<int>(indexValue.number);
            if (index < 0) index += static_cast<int>(base.array->items.size());
            if (index < 0 || index >= static_cast<int>(base.array->items.size())) {
                runtimeError("array index out of range", target.line);
            }
            base.array->items[static_cast<size_t>(index)] = std::move(value);
            return;
        }
        if (base.isObject()) {
            if (!base.object) runtimeError("invalid object", target.line);
            base.object->fields[indexKey(indexValue, target.line)] = std::move(value);
            return;
        }
        runtimeError("cannot index-assign into " + base.typeName(), target.line);
    }

    runtimeError("invalid assignment target", target.line);
}

void Interpreter::dispatchStart() {
    dispatchHandlers("start", "", {});
}

void Interpreter::dispatchUpdate(double dt) {
    lastDelta_ = dt;
    elapsed_ += dt;
    ++frame_;
    dispatchHandlers("update", "", {Value::fromNumber(dt)});
}

void Interpreter::dispatchKey(const std::string& key) {
    dispatchHandlers("key", key, {});
}

void Interpreter::dispatchCollision(uint32_t a, uint32_t b, bool trigger) {
    if (!world_.get(a) || !world_.get(b)) {
        return;
    }
    dispatchHandlers(trigger ? "trigger" : "collision", "",
                     {Value::fromEntity(a), Value::fromEntity(b)});
}

void Interpreter::dispatchCustom(const std::string& name, const std::vector<Value>& args) {
    dispatchHandlers("event", name, args);
}

void Interpreter::dispatchHandlers(const std::string& kind, const std::string& filter,
                                   const std::vector<Value>& args) {
    if (!program_) return;
    if (dispatchDepth_ == 0) {
        budget_ = kExecutionBudget;
    }
    ++dispatchDepth_;
    for (const auto& handler : program_->handlers) {
        bool matches = false;
        if (kind == "event") {
            matches = (handler.kind == "event" && handler.filter == filter) ||
                      (handler.kind == filter);
        } else if (kind == "key") {
            matches = handler.kind == "key" && equalsIgnoreCase(handler.filter, filter);
        } else {
            matches = handler.kind == kind && (filter.empty() || handler.filter == filter);
        }
        if (!matches) continue;

        if (kind == "update" && handler.params.empty()) {
            runHandler(handler, {});
        } else {
            runHandler(handler, args);
        }
    }
    --dispatchDepth_;
}

void Interpreter::runHandler(const HandlerDecl& handler, const std::vector<Value>& args) {
    pushScope();
    for (size_t i = 0; i < handler.params.size(); ++i) {
        define(handler.params[i], i < args.size() ? args[i] : Value::nil(), false, handler.line);
    }

    try {
        execBlock(handler.body, false);
    } catch (ReturnSignal&) {
        // return at handler level simply stops the handler
    } catch (BreakSignal&) {
        reportError(RuntimeError("'break' used outside of a loop", handler.line));
    } catch (ContinueSignal&) {
        reportError(RuntimeError("'continue' used outside of a loop", handler.line));
    } catch (const RuntimeError& error) {
        reportError(error);
    } catch (const std::exception& error) {
        reportError(RuntimeError(error.what(), handler.line));
    } catch (...) {
        reportError(RuntimeError("unknown script error", handler.line));
    }

    popScope();
    world_.sweep();
}

void Interpreter::reportError(const RuntimeError& error) {
    hadError_ = true;
    ++errorCount_;
    const std::string key = std::to_string(error.line()) + ":" + error.what();
    if (reportedErrors_.size() < 100 && reportedErrors_.insert(key).second) {
        std::fprintf(stderr, "[aethryn] runtime error at line %d: %s\n", error.line(), error.what());
    }
}

Entity& Interpreter::requireEntity(const Value& value, int line, const char* context) {
    if (!value.isEntity()) {
        runtimeError(std::string(context) + " expects an entity, got " + value.typeName(), line);
    }
    Entity* entity = world_.get(value.entity);
    if (!entity) {
        runtimeError("entity no longer exists", line);
    }
    return *entity;
}

ComponentData& Interpreter::requireComponent(const Value& value, int line, const char* context) {
    if (!value.isComponent()) {
        runtimeError(std::string(context) + " expects a component, got " + value.typeName(), line);
    }
    Entity* entity = world_.get(value.component.entity);
    if (!entity) {
        runtimeError("entity no longer exists", line);
    }
    ComponentData* component = world_.getComponent(*entity, value.component.name);
    if (!component) {
        runtimeError("entity has no component '" + value.component.name + "'", line);
    }
    return *component;
}

Value Interpreter::makeComponentValue(Entity& entity, ComponentData& component) const {
    return Value::fromComponent(entity.id, component.type);
}

} // namespace aethryn
