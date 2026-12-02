#pragma once

#include "aethryn/value.hpp"

#include <map>
#include <string>
#include <vector>

namespace aethryn {

struct ComponentData {
    std::string type;
    std::map<std::string, Value> fields;
};

struct Entity {
    uint32_t id = 0;
    std::string name;
    std::string prefab;
    bool alive = true;
    std::map<std::string, ComponentData> components;
};

class World {
public:
    World();

    Entity* create(const std::string& name, const std::string& prefab = {});
    Entity* get(uint32_t id);
    const Entity* get(uint32_t id) const;
    Entity* find(const std::string& name);
    std::vector<Entity*> findAll(const std::string& name);
    std::vector<Entity*> all();
    size_t aliveCount() const;

    void destroy(uint32_t id);
    void sweep();
    void clear();

    bool hasTemplate(const std::string& name) const;
    bool isBuiltIn(const std::string& name) const;
    bool registerTemplate(const std::string& name, std::map<std::string, Value> defaults, std::string* error = nullptr);
    const std::map<std::string, std::map<std::string, Value>>& templates() const { return templates_; }

    // Ensures the component exists, applying overrides on top of the template.
    ComponentData* addComponent(Entity& entity, const std::string& type,
                                const std::map<std::string, Value>& overrides, std::string* error = nullptr);
    ComponentData* getComponent(Entity& entity, const std::string& type);
    const ComponentData* getComponent(const Entity& entity, const std::string& type) const;
    bool removeComponent(Entity& entity, const std::string& type);

private:
    std::map<uint32_t, Entity> entities_;
    std::map<std::string, std::map<std::string, Value>> templates_;
    uint32_t nextId_ = 1;
};

const Value* getField(const Entity& entity, const std::string& component, const std::string& field);
Value getFieldOr(const Entity& entity, const std::string& component, const std::string& field, const Value& fallback);
Vec3 getVec3Field(const Entity& entity, const std::string& component, const std::string& field, const Vec3& fallback = {});
double getNumberField(const Entity& entity, const std::string& component, const std::string& field, double fallback = 0.0);
std::string getStringField(const Entity& entity, const std::string& component, const std::string& field, const std::string& fallback = {});
bool getBoolField(const Entity& entity, const std::string& component, const std::string& field, bool fallback = false);
bool setField(Entity& entity, const std::string& component, const std::string& field, const Value& value);

} // namespace aethryn
