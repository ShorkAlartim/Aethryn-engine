#pragma once

#include "aethryn/common.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace aethryn {

struct ArrayData;
struct ObjectData;

enum class ValueType {
    Nil,
    Bool,
    Number,
    String,
    Vec3,
    Color,
    Array,
    Object,
    Entity,
    Component,
};

struct ComponentRef {
    uint32_t entity = 0;
    std::string name;
};

struct Value {
    ValueType type = ValueType::Nil;

    bool boolean = false;
    double number = 0.0;
    std::string string;
    Vec3 vec;
    Color color;
    std::shared_ptr<ArrayData> array;
    std::shared_ptr<ObjectData> object;
    uint32_t entity = 0;
    ComponentRef component;

    Value() = default;

    static Value nil();
    static Value fromBool(bool v);
    static Value fromNumber(double v);
    static Value fromString(std::string v);
    static Value fromVec3(const Vec3& v);
    static Value fromColor(const Color& v);
    static Value fromArray();
    static Value fromArray(std::vector<Value> items);
    static Value fromObject();
    static Value fromObject(std::map<std::string, Value> fields);
    static Value fromEntity(uint32_t id);
    static Value fromComponent(uint32_t id, std::string componentName);

    bool isNil() const { return type == ValueType::Nil; }
    bool isNumber() const { return type == ValueType::Number; }
    bool isString() const { return type == ValueType::String; }
    bool isVec3() const { return type == ValueType::Vec3; }
    bool isColor() const { return type == ValueType::Color; }
    bool isObject() const { return type == ValueType::Object; }
    bool isArray() const { return type == ValueType::Array; }
    bool isEntity() const { return type == ValueType::Entity; }
    bool isComponent() const { return type == ValueType::Component; }

    bool truthy() const;
    bool equals(const Value& other) const;
    std::string typeName() const;
    std::string toString() const;
};

struct ArrayData {
    std::vector<Value> items;
};

struct ObjectData {
    std::map<std::string, Value> fields;
};

Value makeArray(std::vector<Value> items = {});
Value makeObject(std::map<std::string, Value> fields = {});

} // namespace aethryn
