#include "aethryn/world.hpp"

#include <algorithm>

namespace aethryn {

namespace {

std::map<std::string, Value> transformDefaults() {
    return {
        {"position", Value::fromVec3({0.0f, 0.0f, 0.0f})},
        {"rotation", Value::fromVec3({0.0f, 0.0f, 0.0f})},
        {"scale", Value::fromVec3({1.0f, 1.0f, 1.0f})},
    };
}

std::map<std::string, Value> rigidbodyDefaults() {
    return {
        {"type", Value::fromString("static")},
        {"mass", Value::fromNumber(1.0)},
        {"velocity", Value::fromVec3({0.0f, 0.0f, 0.0f})},
        {"gravity", Value::fromBool(true)},
        {"restitution", Value::fromNumber(0.1)},
        {"friction", Value::fromNumber(0.6)},
        {"damping", Value::fromNumber(0.0)},
    };
}

std::map<std::string, Value> colliderDefaults() {
    return {
        {"shape", Value::fromString("box")},
        {"size", Value::fromVec3({1.0f, 1.0f, 1.0f})},
        {"radius", Value::fromNumber(0.5)},
        {"offset", Value::fromVec3({0.0f, 0.0f, 0.0f})},
        {"axis_x", Value::fromVec3({1.0f, 0.0f, 0.0f})},
        {"axis_y", Value::fromVec3({0.0f, 1.0f, 0.0f})},
        {"axis_z", Value::fromVec3({0.0f, 0.0f, 1.0f})},
        {"asset", Value::fromString("")},
        {"friction", Value::fromNumber(-1.0)},
        {"side_friction", Value::fromNumber(0.0)},
        {"direction", Value::fromString("north")},
        {"trigger", Value::fromBool(false)},
        {"enabled", Value::fromBool(true)},
    };
}

std::map<std::string, Value> meshDefaults() {
    return {
        {"primitive", Value::fromString("cube")},
        {"asset", Value::fromString("")},
        {"texture", Value::fromString("")},
        {"color", Value::fromColor({0.78f, 0.82f, 0.90f, 1.0f})},
        {"visible", Value::fromBool(true)},
    };
}

std::map<std::string, Value> modelDefaults() {
    return {
        {"path", Value::fromString("")},
        {"texture", Value::fromString("")},
        {"color", Value::fromColor({1.0f, 1.0f, 1.0f, 1.0f})},
        {"visible", Value::fromBool(true)},
    };
}

} // namespace

World::World() {
    templates_["Transform"] = transformDefaults();
    templates_["Rigidbody"] = rigidbodyDefaults();
    templates_["Collider"] = colliderDefaults();
    templates_["Mesh"] = meshDefaults();
    templates_["Model"] = modelDefaults();
}

Entity* World::create(const std::string& name, const std::string& prefab) {
    Entity e;
    e.id = nextId_++;
    e.name = name;
    e.prefab = prefab;
    auto [it, inserted] = entities_.emplace(e.id, std::move(e));
    (void)inserted;
    return &it->second;
}

Entity* World::get(uint32_t id) {
    auto it = entities_.find(id);
    if (it == entities_.end() || !it->second.alive) {
        return nullptr;
    }
    return &it->second;
}

const Entity* World::get(uint32_t id) const {
    auto it = entities_.find(id);
    if (it == entities_.end() || !it->second.alive) {
        return nullptr;
    }
    return &it->second;
}

Entity* World::find(const std::string& name) {
    for (auto& [id, entity] : entities_) {
        (void)id;
        if (entity.alive && entity.name == name) {
            return &entity;
        }
    }
    return nullptr;
}

std::vector<Entity*> World::findAll(const std::string& name) {
    std::vector<Entity*> result;
    for (auto& [id, entity] : entities_) {
        (void)id;
        if (entity.alive && entity.name == name) {
            result.push_back(&entity);
        }
    }
    return result;
}

std::vector<Entity*> World::all() {
    std::vector<Entity*> result;
    result.reserve(entities_.size());
    for (auto& [id, entity] : entities_) {
        (void)id;
        if (entity.alive) {
            result.push_back(&entity);
        }
    }
    return result;
}

size_t World::aliveCount() const {
    size_t n = 0;
    for (const auto& [id, entity] : entities_) {
        (void)id;
        if (entity.alive) {
            ++n;
        }
    }
    return n;
}

void World::destroy(uint32_t id) {
    auto it = entities_.find(id);
    if (it != entities_.end()) {
        it->second.alive = false;
    }
}

void World::sweep() {
    for (auto it = entities_.begin(); it != entities_.end();) {
        if (!it->second.alive) {
            it = entities_.erase(it);
        } else {
            ++it;
        }
    }
}

void World::clear() {
    entities_.clear();
    // Keep nextId_ monotonic so stale script handles never alias new entities.
}

bool World::hasTemplate(const std::string& name) const {
    return templates_.find(name) != templates_.end();
}

bool World::isBuiltIn(const std::string& name) const {
    return name == "Transform" || name == "Rigidbody" || name == "Collider" ||
           name == "Mesh" || name == "Model";
}

bool World::registerTemplate(const std::string& name, std::map<std::string, Value> defaults, std::string* error) {
    if (isBuiltIn(name)) {
        if (error) *error = "component '" + name + "' is built-in and cannot be redefined";
        return false;
    }
    if (name.empty()) {
        if (error) *error = "component name cannot be empty";
        return false;
    }
    templates_[name] = std::move(defaults);
    return true;
}

ComponentData* World::addComponent(Entity& entity, const std::string& type,
                                   const std::map<std::string, Value>& overrides, std::string* error) {
    auto tmpl = templates_.find(type);
    if (tmpl == templates_.end()) {
        if (error) *error = "unknown component type '" + type + "'";
        return nullptr;
    }
    for (const auto& [key, value] : overrides) {
        (void)value;
        if (tmpl->second.find(key) == tmpl->second.end()) {
            if (error) *error = "component '" + type + "' has no field '" + key + "'";
            return nullptr;
        }
    }
    auto it = entity.components.find(type);
    if (it == entity.components.end()) {
        ComponentData data;
        data.type = type;
        data.fields = tmpl->second;
        it = entity.components.emplace(type, std::move(data)).first;
    }
    for (const auto& [key, value] : overrides) {
        it->second.fields[key] = value;
    }
    return &it->second;
}

ComponentData* World::getComponent(Entity& entity, const std::string& type) {
    auto it = entity.components.find(type);
    return it == entity.components.end() ? nullptr : &it->second;
}

const ComponentData* World::getComponent(const Entity& entity, const std::string& type) const {
    auto it = entity.components.find(type);
    return it == entity.components.end() ? nullptr : &it->second;
}

bool World::removeComponent(Entity& entity, const std::string& type) {
    return entity.components.erase(type) > 0;
}

const Value* getField(const Entity& entity, const std::string& component, const std::string& field) {
    const ComponentData* comp = nullptr;
    auto it = entity.components.find(component);
    if (it != entity.components.end()) {
        comp = &it->second;
    }
    if (!comp) {
        return nullptr;
    }
    auto fit = comp->fields.find(field);
    return fit == comp->fields.end() ? nullptr : &fit->second;
}

Value getFieldOr(const Entity& entity, const std::string& component, const std::string& field, const Value& fallback) {
    const Value* value = getField(entity, component, field);
    return value ? *value : fallback;
}

Vec3 getVec3Field(const Entity& entity, const std::string& component, const std::string& field, const Vec3& fallback) {
    const Value* value = getField(entity, component, field);
    return value && value->isVec3() ? value->vec : fallback;
}

double getNumberField(const Entity& entity, const std::string& component, const std::string& field, double fallback) {
    const Value* value = getField(entity, component, field);
    return value && value->isNumber() ? value->number : fallback;
}

std::string getStringField(const Entity& entity, const std::string& component, const std::string& field, const std::string& fallback) {
    const Value* value = getField(entity, component, field);
    return value && value->isString() ? value->string : fallback;
}

bool getBoolField(const Entity& entity, const std::string& component, const std::string& field, bool fallback) {
    const Value* value = getField(entity, component, field);
    if (!value) return fallback;
    if (value->type == ValueType::Bool) return value->boolean;
    if (value->type == ValueType::Number) return value->number != 0.0;
    return fallback;
}

bool setField(Entity& entity, const std::string& component, const std::string& field, const Value& value) {
    auto it = entity.components.find(component);
    if (it == entity.components.end()) {
        return false;
    }
    it->second.fields[field] = value;
    return true;
}

} // namespace aethryn
