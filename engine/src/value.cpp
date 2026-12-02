#include "aethryn/value.hpp"

#include <cmath>
#include <sstream>

namespace aethryn {

Value Value::nil() { return Value{}; }

Value Value::fromBool(bool v) {
    Value r;
    r.type = ValueType::Bool;
    r.boolean = v;
    return r;
}

Value Value::fromNumber(double v) {
    Value r;
    r.type = ValueType::Number;
    r.number = v;
    return r;
}

Value Value::fromString(std::string v) {
    Value r;
    r.type = ValueType::String;
    r.string = std::move(v);
    return r;
}

Value Value::fromVec3(const Vec3& v) {
    Value r;
    r.type = ValueType::Vec3;
    r.vec = v;
    return r;
}

Value Value::fromColor(const Color& v) {
    Value r;
    r.type = ValueType::Color;
    r.color = v;
    return r;
}

Value Value::fromArray() { return fromArray({}); }

Value Value::fromArray(std::vector<Value> items) {
    Value r;
    r.type = ValueType::Array;
    r.array = std::make_shared<ArrayData>();
    r.array->items = std::move(items);
    return r;
}

Value Value::fromObject() { return fromObject({}); }

Value Value::fromObject(std::map<std::string, Value> fields) {
    Value r;
    r.type = ValueType::Object;
    r.object = std::make_shared<ObjectData>();
    r.object->fields = std::move(fields);
    return r;
}

Value Value::fromEntity(uint32_t id) {
    Value r;
    r.type = ValueType::Entity;
    r.entity = id;
    return r;
}

Value Value::fromComponent(uint32_t id, std::string componentName) {
    Value r;
    r.type = ValueType::Component;
    r.entity = id;
    r.component = ComponentRef{id, std::move(componentName)};
    return r;
}

bool Value::truthy() const {
    switch (type) {
        case ValueType::Nil: return false;
        case ValueType::Bool: return boolean;
        case ValueType::Number: return number != 0.0;
        case ValueType::String: return !string.empty();
        case ValueType::Vec3: return vec.lengthSq() > 1e-12f;
        case ValueType::Color: return color.a > 0.0f;
        case ValueType::Array: return array && !array->items.empty();
        case ValueType::Object: return object && !object->fields.empty();
        case ValueType::Entity: return entity != 0;
        case ValueType::Component: return component.entity != 0 && !component.name.empty();
    }
    return false;
}

bool Value::equals(const Value& other) const {
    if (type != other.type) {
        return false;
    }
    switch (type) {
        case ValueType::Nil: return true;
        case ValueType::Bool: return boolean == other.boolean;
        case ValueType::Number: return number == other.number;
        case ValueType::String: return string == other.string;
        case ValueType::Vec3: return vec.x == other.vec.x && vec.y == other.vec.y && vec.z == other.vec.z;
        case ValueType::Color:
            return color.r == other.color.r && color.g == other.color.g &&
                   color.b == other.color.b && color.a == other.color.a;
        case ValueType::Array: return array == other.array;
        case ValueType::Object: return object == other.object;
        case ValueType::Entity: return entity == other.entity;
        case ValueType::Component: return component.entity == other.component.entity && component.name == other.component.name;
    }
    return false;
}

std::string Value::typeName() const {
    switch (type) {
        case ValueType::Nil: return "nil";
        case ValueType::Bool: return "bool";
        case ValueType::Number: return "number";
        case ValueType::String: return "string";
        case ValueType::Vec3: return "vec3";
        case ValueType::Color: return "color";
        case ValueType::Array: return "array";
        case ValueType::Object: return "object";
        case ValueType::Entity: return "entity";
        case ValueType::Component: return "component";
    }
    return "unknown";
}

std::string Value::toString() const {
    switch (type) {
        case ValueType::Nil: return "nil";
        case ValueType::Bool: return boolean ? "true" : "false";
        case ValueType::Number: {
            std::ostringstream os;
            os.precision(6);
            os << number;
            return os.str();
        }
        case ValueType::String: return string;
        case ValueType::Vec3: return aethryn::toString(vec);
        case ValueType::Color: return aethryn::toString(color);
        case ValueType::Array: {
            std::ostringstream os;
            os << "[";
            if (array) {
                for (size_t i = 0; i < array->items.size(); ++i) {
                    if (i > 0) os << ", ";
                    os << array->items[i].toString();
                }
            }
            os << "]";
            return os.str();
        }
        case ValueType::Object: {
            std::ostringstream os;
            os << "{";
            if (object) {
                bool first = true;
                for (const auto& [k, v] : object->fields) {
                    if (!first) os << ", ";
                    first = false;
                    os << k << ": " << v.toString();
                }
            }
            os << "}";
            return os.str();
        }
        case ValueType::Entity: {
            std::ostringstream os;
            os << "entity#" << entity;
            return os.str();
        }
        case ValueType::Component: {
            std::ostringstream os;
            os << "entity#" << component.entity << "." << component.name;
            return os.str();
        }
    }
    return "nil";
}

Value makeArray(std::vector<Value> items) {
    return Value::fromArray(std::move(items));
}

Value makeObject(std::map<std::string, Value> fields) {
    return Value::fromObject(std::move(fields));
}

} // namespace aethryn
