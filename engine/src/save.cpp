#include "aethryn/save.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace aethryn {

namespace {

void writeEscaped(std::ostream& os, const std::string& text) {
    os << '"';
    for (unsigned char c : text) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\b': os << "\\b"; break;
            case '\f': os << "\\f"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) {
                    os << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                       << static_cast<int>(c) << std::dec << std::setfill(' ');
                } else {
                    os << static_cast<char>(c);
                }
                break;
        }
    }
    os << '"';
}

bool writeValue(std::ostream& os, const Value& value, std::string& error) {
    switch (value.type) {
        case ValueType::Nil:
            os << "null";
            return true;
        case ValueType::Bool:
            os << (value.boolean ? "true" : "false");
            return true;
        case ValueType::Number:
            if (!std::isfinite(value.number)) {
                error = "cannot save a non-finite number";
                return false;
            }
            os << std::setprecision(17) << value.number;
            return true;
        case ValueType::String:
            writeEscaped(os, value.string);
            return true;
        case ValueType::Vec3:
            os << "{\"$vec3\":[" << std::setprecision(17)
               << value.vec.x << "," << value.vec.y << "," << value.vec.z << "]}";
            return true;
        case ValueType::Color:
            os << "{\"$color\":[" << std::setprecision(17)
               << value.color.r << "," << value.color.g << "," << value.color.b
               << "," << value.color.a << "]}";
            return true;
        case ValueType::Array:
            os << '[';
            if (value.array) {
                for (size_t i = 0; i < value.array->items.size(); ++i) {
                    if (i > 0) os << ',';
                    if (!writeValue(os, value.array->items[i], error)) return false;
                }
            }
            os << ']';
            return true;
        case ValueType::Object:
            os << '{';
            if (value.object) {
                bool first = true;
                for (const auto& [key, item] : value.object->fields) {
                    if (!first) os << ',';
                    first = false;
                    writeEscaped(os, key);
                    os << ':';
                    if (!writeValue(os, item, error)) return false;
                }
            }
            os << '}';
            return true;
        case ValueType::Entity:
        case ValueType::Component:
            error = "entities and components cannot be saved directly";
            return false;
    }
    error = "unsupported save value";
    return false;
}

class JsonParser {
public:
    explicit JsonParser(std::string text) : text_(std::move(text)) {}

    bool parse(Value& out, std::string& error) {
        skipWhitespace();
        if (!parseValue(out)) {
            error = error_ + " at offset " + std::to_string(pos_);
            return false;
        }
        skipWhitespace();
        if (pos_ != text_.size()) {
            error = "unexpected trailing data at offset " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    std::string text_;
    size_t pos_ = 0;
    std::string error_;

    void skipWhitespace() {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool parseValue(Value& out) {
        skipWhitespace();
        if (pos_ >= text_.size()) {
            error_ = "unexpected end of JSON";
            return false;
        }
        const char c = text_[pos_];
        if (c == '{') return parseObject(out);
        if (c == '[') return parseArray(out);
        if (c == '"') {
            std::string text;
            if (!parseString(text)) return false;
            out = Value::fromString(std::move(text));
            return true;
        }
        if (c == 't') {
            if (text_.compare(pos_, 4, "true") == 0) {
                pos_ += 4;
                out = Value::fromBool(true);
                return true;
            }
        }
        if (c == 'f') {
            if (text_.compare(pos_, 5, "false") == 0) {
                pos_ += 5;
                out = Value::fromBool(false);
                return true;
            }
        }
        if (c == 'n') {
            if (text_.compare(pos_, 4, "null") == 0) {
                pos_ += 4;
                out = Value::nil();
                return true;
            }
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parseNumber(out);
        }
        error_ = "invalid JSON value";
        return false;
    }

    bool parseObject(Value& out) {
        ++pos_; // {
        std::map<std::string, Value> fields;
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == '}') {
            ++pos_;
            out = Value::fromObject(std::move(fields));
            return true;
        }
        while (pos_ < text_.size()) {
            skipWhitespace();
            if (pos_ >= text_.size() || text_[pos_] != '"') {
                error_ = "expected object key";
                return false;
            }
            std::string key;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (pos_ >= text_.size() || text_[pos_] != ':') {
                error_ = "expected ':' after object key";
                return false;
            }
            ++pos_;
            Value value;
            if (!parseValue(value)) return false;
            fields[key] = std::move(value);
            skipWhitespace();
            if (pos_ >= text_.size()) {
                error_ = "unterminated object";
                return false;
            }
            if (text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (text_[pos_] == '}') {
                ++pos_;
                if (fields.size() == 1) {
                    const auto& [tag, tagged] = *fields.begin();
                    if ((tag == "$vec3" || tag == "$color") && tagged.isArray() && tagged.array) {
                        const auto& values = tagged.array->items;
                        if (tag == "$vec3" && values.size() == 3 &&
                            values[0].isNumber() && values[1].isNumber() && values[2].isNumber()) {
                            out = Value::fromVec3({static_cast<float>(values[0].number),
                                                   static_cast<float>(values[1].number),
                                                   static_cast<float>(values[2].number)});
                            return true;
                        }
                        if (tag == "$color" && values.size() == 4 &&
                            values[0].isNumber() && values[1].isNumber() &&
                            values[2].isNumber() && values[3].isNumber()) {
                            out = Value::fromColor(Color{static_cast<float>(values[0].number),
                                                         static_cast<float>(values[1].number),
                                                         static_cast<float>(values[2].number),
                                                         static_cast<float>(values[3].number)});
                            return true;
                        }
                    }
                }
                out = Value::fromObject(std::move(fields));
                return true;
            }
            error_ = "expected ',' or '}' in object";
            return false;
        }
        error_ = "unterminated object";
        return false;
    }

    bool parseArray(Value& out) {
        ++pos_; // [
        std::vector<Value> items;
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == ']') {
            ++pos_;
            out = Value::fromArray(std::move(items));
            return true;
        }
        while (pos_ < text_.size()) {
            Value value;
            if (!parseValue(value)) return false;
            items.push_back(std::move(value));
            skipWhitespace();
            if (pos_ >= text_.size()) {
                error_ = "unterminated array";
                return false;
            }
            if (text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (text_[pos_] == ']') {
                ++pos_;
                out = Value::fromArray(std::move(items));
                return true;
            }
            error_ = "expected ',' or ']' in array";
            return false;
        }
        error_ = "unterminated array";
        return false;
    }

    bool parseString(std::string& out) {
        ++pos_; // opening quote
        out.clear();
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') return true;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= text_.size()) {
                error_ = "unterminated escape";
                return false;
            }
            const char esc = text_[pos_++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    if (pos_ + 4 > text_.size()) {
                        error_ = "invalid unicode escape";
                        return false;
                    }
                    unsigned code = 0;
                    for (int i = 0; i < 4; ++i) {
                        const char h = text_[pos_++];
                        code <<= 4;
                        if (h >= '0' && h <= '9') code |= static_cast<unsigned>(h - '0');
                        else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned>(h - 'A' + 10);
                        else {
                            error_ = "invalid unicode escape";
                            return false;
                        }
                    }
                    if (code <= 0x7F) {
                        out.push_back(static_cast<char>(code));
                    } else if (code <= 0x7FF) {
                        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    } else {
                        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
                        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
                        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
                    }
                    break;
                }
                default:
                    error_ = "unknown escape sequence";
                    return false;
            }
        }
        error_ = "unterminated string";
        return false;
    }

    bool parseNumber(Value& out) {
        const size_t start = pos_;
        if (pos_ < text_.size() && text_[pos_] == '-') ++pos_;
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        const std::string token = text_.substr(start, pos_ - start);
        if (token.empty() || token == "-") {
            error_ = "invalid number";
            return false;
        }
        try {
            const double number = std::stod(token);
            if (!std::isfinite(number)) {
                error_ = "non-finite number";
                return false;
            }
            out = Value::fromNumber(number);
            return true;
        } catch (const std::exception&) {
            error_ = "invalid number";
            return false;
        }
    }
};

} // namespace

SaveManager::SaveManager(std::string directory) : directory_(std::move(directory)) {}

void SaveManager::setDirectory(std::string directory) {
    directory_ = std::move(directory);
    cache_.clear();
    loaded_.clear();
}

bool SaveManager::validSlot(const std::string& slot) {
    lastError_.clear();
    if (slot.empty() || slot.size() > 64) {
        lastError_ = "save slot must be 1..64 characters";
        return false;
    }
    for (char c : slot) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            lastError_ = "save slot may only contain letters, digits, '_' and '-'";
            return false;
        }
    }
    return true;
}

std::string SaveManager::pathFor(const std::string& slot) const {
    return (std::filesystem::path(directory_) / (slot + ".aesave.json")).string();
}

bool SaveManager::loadSlot(const std::string& slot) {
    if (loaded_.find(slot) != loaded_.end()) return true;
    const std::string path = pathFor(slot);
    if (!std::filesystem::exists(path)) {
        cache_[slot] = {};
        loaded_.insert(slot);
        return true;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        lastError_ = "cannot open save file '" + path + "'";
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    Value root;
    std::string parseError;
    JsonParser parser(buffer.str());
    if (!parser.parse(root, parseError)) {
        lastError_ = "cannot parse save file '" + path + "': " + parseError;
        return false;
    }
    if (!root.isObject() || !root.object) {
        lastError_ = "save file '" + path + "' must contain a JSON object";
        return false;
    }
    cache_[slot] = root.object->fields;
    loaded_.insert(slot);
    return true;
}

bool SaveManager::saveSlot(const std::string& slot) {
    std::error_code ec;
    std::filesystem::create_directories(directory_, ec);
    if (ec) {
        lastError_ = "cannot create save directory: " + ec.message();
        return false;
    }
    const std::string path = pathFor(slot);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        lastError_ = "cannot write save file '" + path + "'";
        return false;
    }
    out << '{';
    bool first = true;
    for (const auto& [key, value] : cache_[slot]) {
        if (!first) out << ',';
        first = false;
        writeEscaped(out, key);
        out << ':';
        std::string error;
        if (!writeValue(out, value, error)) {
            lastError_ = error;
            return false;
        }
    }
    out << '}';
    if (!out.good()) {
        lastError_ = "write error in save file '" + path + "'";
        return false;
    }
    return true;
}

bool SaveManager::read(const std::string& slot, const std::string& key, Value& out) {
    if (!validSlot(slot) || !loadSlot(slot)) return false;
    auto slotIt = cache_.find(slot);
    if (slotIt == cache_.end()) return false;
    auto it = slotIt->second.find(key);
    if (it == slotIt->second.end()) return false;
    out = it->second;
    return true;
}

bool SaveManager::has(const std::string& slot, const std::string& key) {
    if (!validSlot(slot) || !loadSlot(slot)) return false;
    auto slotIt = cache_.find(slot);
    return slotIt != cache_.end() && slotIt->second.find(key) != slotIt->second.end();
}

bool SaveManager::exists(const std::string& slot) const {
    if (slot.empty() || slot.size() > 64) return false;
    for (char c : slot) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return std::filesystem::exists(pathFor(slot));
}

bool SaveManager::write(const std::string& slot, const std::string& key, const Value& value) {
    if (!validSlot(slot) || !loadSlot(slot)) return false;
    cache_[slot][key] = value;
    return saveSlot(slot);
}

bool SaveManager::erase(const std::string& slot, const std::string& key) {
    if (!validSlot(slot) || !loadSlot(slot)) return false;
    cache_[slot].erase(key);
    return saveSlot(slot);
}

bool SaveManager::clear(const std::string& slot) {
    if (!validSlot(slot)) return false;
    cache_.erase(slot);
    loaded_.erase(slot);
    std::error_code ec;
    std::filesystem::remove(pathFor(slot), ec);
    if (ec) {
        lastError_ = "cannot remove save file: " + ec.message();
        return false;
    }
    return true;
}

} // namespace aethryn
