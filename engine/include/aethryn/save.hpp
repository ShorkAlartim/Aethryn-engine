#pragma once

#include "aethryn/value.hpp"

#include <map>
#include <set>
#include <string>

namespace aethryn {

class SaveManager {
public:
    explicit SaveManager(std::string directory = ".aethryn_saves");

    void setDirectory(std::string directory);
    const std::string& directory() const { return directory_; }

    bool read(const std::string& slot, const std::string& key, Value& out);
    bool has(const std::string& slot, const std::string& key);
    bool exists(const std::string& slot) const;

    bool write(const std::string& slot, const std::string& key, const Value& value);
    bool erase(const std::string& slot, const std::string& key);
    bool clear(const std::string& slot);

    std::string pathFor(const std::string& slot) const;
    const std::string& lastError() const { return lastError_; }

private:
    std::string directory_;
    std::map<std::string, std::map<std::string, Value>> cache_;
    std::set<std::string> loaded_;
    std::string lastError_;

    bool validSlot(const std::string& slot);
    bool loadSlot(const std::string& slot);
    bool saveSlot(const std::string& slot);
};

} // namespace aethryn
