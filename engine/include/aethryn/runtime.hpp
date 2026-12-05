#pragma once

#include "aethryn/ast.hpp"

#include <memory>
#include <string>

namespace aethryn {

struct RunOptions {
    bool headless = false;
    int maxFrames = 0; // 0 = unlimited (300 in headless mode unless the script calls quit())
    bool verbose = false;
    std::string assetRoot;
    std::string netMode; // "", "host" or "client"
    std::string netPeer = "127.0.0.1";
    int netPort = 7777;
};

std::unique_ptr<Program> parseSource(const std::string& source);

int runProgram(std::unique_ptr<Program> program, const std::string& scriptPath,
               const RunOptions& options);

} // namespace aethryn
