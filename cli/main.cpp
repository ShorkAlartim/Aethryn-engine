#include "aethryn/assets.hpp"
#include "aethryn/errors.hpp"
#include "aethryn/input.hpp"
#include "aethryn/interpreter.hpp"
#include "aethryn/lexer.hpp"
#include "aethryn/nav.hpp"
#include "aethryn/physics.hpp"
#include "aethryn/runtime.hpp"
#include "aethryn/save.hpp"
#include "aethryn/world.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

constexpr const char* kVersion = "0.1.1";
constexpr const char* kEmbeddedMagic = "AETHBIN1";
constexpr const char* kEmbeddedMagicObfuscated = "AETHBIN2";

#pragma pack(push, 1)
struct EmbeddedFooter {
    char magic[8];
    uint64_t size;
};
#pragma pack(pop)

std::string jsonEscape(const std::string& value) {
    std::string result;
    result.reserve(value.size());
    for (char c : value) {
        switch (c) {
            case '\\': result += "\\\\"; break;
            case '"': result += "\\\""; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += c; break;
        }
    }
    return result;
}


bool isWordToken(aethryn::TokenType type) {
    return type == aethryn::TokenType::Identifier ||
           type == aethryn::TokenType::Keyword ||
           type == aethryn::TokenType::Number;
}

bool isOperatorToken(aethryn::TokenType type) {
    using T = aethryn::TokenType;
    switch (type) {
        case T::Dot:
        case T::DotDot:
        case T::DotDotLess:
        case T::Plus:
        case T::Minus:
        case T::Star:
        case T::Slash:
        case T::Percent:
        case T::Assign:
        case T::Equal:
        case T::NotEqual:
        case T::Less:
        case T::LessEqual:
        case T::Greater:
        case T::GreaterEqual:
        case T::AndAnd:
        case T::OrOr:
        case T::Bang:
        case T::PlusAssign:
        case T::MinusAssign:
        case T::StarAssign:
        case T::SlashAssign:
        case T::PercentAssign:
            return true;
        default:
            return false;
    }
}

std::string escapeStringToken(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '\0': out += "\\0"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string tokenText(const aethryn::Token& token) {
    if (token.type == aethryn::TokenType::String) {
        return "\"" + escapeStringToken(token.text) + "\"";
    }
    return token.text;
}

std::string minifySource(const std::string& source) {
    aethryn::Lexer lexer(source);
    std::vector<aethryn::Token> tokens = lexer.tokenize();
    std::string out;
    out.reserve(source.size() / 2);

    aethryn::TokenType previousType = aethryn::TokenType::End;
    std::string previousText;
    bool first = true;

    for (const aethryn::Token& token : tokens) {
        if (token.type == aethryn::TokenType::End) break;
        if (!first) {
            bool separator = false;
            if (isWordToken(previousType) && isWordToken(token.type)) {
                separator = true;
            } else if (isOperatorToken(previousType) && isOperatorToken(token.type)) {
                separator = true;
            } else if (previousType == aethryn::TokenType::Number &&
                       (token.type == aethryn::TokenType::Dot ||
                        token.type == aethryn::TokenType::DotDot)) {
                separator = true;
            } else if (previousType == aethryn::TokenType::Slash &&
                       (token.type == aethryn::TokenType::Slash ||
                        token.type == aethryn::TokenType::Star)) {
                separator = true;
            }
            if (separator) out.push_back(' ');
        }
        out += tokenText(token);
        previousType = token.type;
        previousText = token.text;
        first = false;
    }
    (void)previousText;
    return out;
}

void xorPayload(std::string& data) {
    uint32_t state = 0x9E3779B9u ^ static_cast<uint32_t>(data.size());
    for (char& byte : data) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        byte = static_cast<char>(static_cast<unsigned char>(byte) ^ static_cast<unsigned char>(state & 0xFFu));
    }
}

std::string readTextFile(const fs::path& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open file '" + path.string() + "'";
        return {};
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in.good() && !in.eof()) {
        error = "cannot read file '" + path.string() + "'";
        return {};
    }
    return buffer.str();
}

std::string expandIncludesImpl(const fs::path& filePath, const std::string& source,
                               std::string& error, std::set<std::string>& active, int depth) {
    if (depth > 32) {
        error = "include depth limit exceeded";
        return {};
    }
    std::error_code ec;
    fs::path canonical = fs::weakly_canonical(filePath, ec);
    if (ec) canonical = filePath;
    const std::string key = canonical.string();
    if (active.count(key) != 0) {
        error = "include cycle: '" + key + "'";
        return {};
    }
    active.insert(key);

    std::istringstream input(source);
    std::ostringstream output;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t first = line.find_first_not_of(" \t");
        bool handled = false;
        if (first != std::string::npos && line.compare(first, 7, "include") == 0) {
            const size_t after = first + 7;
            if (after < line.size() && (line[after] == ' ' || line[after] == '\t')) {
                const size_t quote1 = line.find('"', after);
                const size_t quote2 = quote1 == std::string::npos ? std::string::npos
                                                                  : line.find('"', quote1 + 1);
                if (quote1 != std::string::npos && quote2 != std::string::npos) {
                    const std::string tail = line.substr(quote2 + 1);
                    if (tail.find_first_not_of(" \t") == std::string::npos) {
                        const std::string includeName = line.substr(quote1 + 1, quote2 - quote1 - 1);
                        const fs::path includePath = canonical.parent_path() / includeName;
                        std::string includeError;
                        const std::string includeSource = readTextFile(includePath, includeError);
                        if (!includeError.empty()) {
                            error = includeError + " (included from '" + filePath.string() + "')";
                            active.erase(key);
                            return {};
                        }
                        std::string expanded = expandIncludesImpl(includePath, includeSource, error,
                                                                  active, depth + 1);
                        if (!error.empty()) {
                            active.erase(key);
                            return {};
                        }
                        const std::string indent = line.substr(0, first);
                        std::istringstream includeStream(expanded);
                        std::string includeLine;
                        while (std::getline(includeStream, includeLine)) {
                            if (!includeLine.empty() && includeLine.back() == '\r') {
                                includeLine.pop_back();
                            }
                            if (!includeLine.empty()) output << indent;
                            output << includeLine << '\n';
                        }
                        handled = true;
                    }
                }
            }
        }
        if (!handled) output << line << '\n';
    }
    active.erase(key);
    return output.str();
}

std::string expandIncludes(const fs::path& filePath, const std::string& source,
                           std::string& error) {
    std::set<std::string> active;
    return expandIncludesImpl(filePath, source, error, active, 0);
}

std::string selfExecutablePath(const char* argv0) {
#if defined(_WIN32)
    char buffer[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameA(nullptr, buffer, static_cast<DWORD>(sizeof(buffer)));
    if (length > 0) {
        return std::string(buffer, length);
    }
#elif defined(__linux__)
    char buffer[4096];
    const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        return std::string(buffer);
    }
#endif
    std::error_code ec;
    const fs::path path = fs::weakly_canonical(fs::absolute(argv0 ? argv0 : "aethryn"), ec);
    return ec ? std::string(argv0 ? argv0 : "aethryn") : path.string();
}

std::string readEmbeddedScript(const std::string& executablePath) {
    std::ifstream in(executablePath, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const std::streamoff end = in.tellg();
    if (end < static_cast<std::streamoff>(sizeof(EmbeddedFooter))) return {};
    in.seekg(end - static_cast<std::streamoff>(sizeof(EmbeddedFooter)));
    EmbeddedFooter footer{};
    in.read(reinterpret_cast<char*>(&footer), sizeof(footer));
    const bool obfuscated = in && std::memcmp(footer.magic, kEmbeddedMagicObfuscated, 8) == 0;
    if (!in || (!obfuscated && std::memcmp(footer.magic, kEmbeddedMagic, 8) != 0)) return {};
    const uint64_t maxScriptSize = 64ull * 1024ull * 1024ull;
    if (footer.size == 0 || footer.size > maxScriptSize) return {};
    const std::streamoff payloadStart = end - static_cast<std::streamoff>(sizeof(EmbeddedFooter)) -
                                        static_cast<std::streamoff>(footer.size);
    if (payloadStart < 0) return {};
    in.seekg(payloadStart);
    std::string script(static_cast<size_t>(footer.size), '\0');
    in.read(script.data(), static_cast<std::streamsize>(script.size()));
    if (!in) return {};
    if (obfuscated) xorPayload(script);
    return script;
}

void printSourceError(const std::string& path, const std::string& source, const aethryn::SourceError& error) {
    std::fprintf(stderr, "%s:%d:%d: error: %s\n", path.c_str(), error.line(), error.column(), error.what());
    if (error.line() <= 0) return;

    std::istringstream stream(source);
    std::string line;
    int current = 1;
    while (std::getline(stream, line)) {
        if (current == error.line()) {
            std::fprintf(stderr, "  %4d | %s\n", current, line.c_str());
            if (error.column() > 0) {
                std::fprintf(stderr, "       | ");
                for (int i = 1; i < error.column(); ++i) {
                    std::fputc(line.size() >= static_cast<size_t>(i) && line[static_cast<size_t>(i - 1)] == '\t' ? '\t' : ' ',
                               stderr);
                }
                std::fprintf(stderr, "^\n");
            }
            break;
        }
        ++current;
    }
}

void printUsage() {
    std::printf(
        "AETHRYN %s — игровой движок с собственным языком .ae\n\n"
        "Использование:\n"
        "  aethryn run <game.ae> [--headless] [--frames N] [--verbose] [--asset-root DIR]\n"
        "               [--host | --join <ip>] [--port N]\n"
        "  aethryn check <game.ae>\n"
        "  aethryn build <game.ae> [-o <app>] [--copy-assets] [--obfuscate]\n"
        "  aethryn obfuscate <game.ae> [-o <output.ae>]\n"
        "  aethryn import <file|dir> [-o <output-dir>]\n"
        "  aethryn new <project-dir>\n"
        "  aethryn --version\n"
        "  aethryn help\n\n"
        "Примеры:\n"
        "  aethryn run examples/hello_world.ae\n"
        "  aethryn run examples/physics_playground.ae --headless --frames 120\n"
        "  aethryn build examples/hello_world.ae -o hello --obfuscate\n"
        "  aethryn obfuscate games/fps/game.ae -o build/game.obfuscated.ae\n"
        "  aethryn import examples/assets -o examples/assets/imported\n",
        kVersion);
}

int commandRun(const std::vector<std::string>& args, const std::string& selfPath) {
    (void)selfPath;
    std::string scriptPath;
    aethryn::RunOptions options;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--headless") {
            options.headless = true;
        } else if (arg == "--verbose") {
            options.verbose = true;
        } else if (arg == "--frames") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] --frames requires a number\n");
                return 1;
            }
            options.maxFrames = std::max(0, std::atoi(args[++i].c_str()));
        } else if (arg == "--asset-root") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] --asset-root requires a directory\n");
                return 1;
            }
            options.assetRoot = args[++i];
        } else if (arg == "--host") {
            options.netMode = "host";
        } else if (arg == "--join") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] --join requires an IPv4 address\n");
                return 1;
            }
            options.netMode = "client";
            options.netPeer = args[++i];
        } else if (arg == "--port") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] --port requires a number\n");
                return 1;
            }
            options.netPort = std::max(1, std::min(65535, std::atoi(args[++i].c_str())));
        } else if (!arg.empty() && arg[0] == '-') {
            std::fprintf(stderr, "[aethryn] unknown option '%s'\n", arg.c_str());
            return 1;
        } else if (scriptPath.empty()) {
            scriptPath = arg;
        } else {
            std::fprintf(stderr, "[aethryn] unexpected argument '%s'\n", arg.c_str());
            return 1;
        }
    }
    if (scriptPath.empty()) {
        std::fprintf(stderr, "[aethryn] run requires a .ae script\n");
        return 1;
    }

    std::string error;
    std::string source = readTextFile(scriptPath, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }
    source = expandIncludes(scriptPath, source, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }

    try {
        auto program = aethryn::parseSource(source);
        return aethryn::runProgram(std::move(program), scriptPath, options);
    } catch (const aethryn::SourceError& sourceError) {
        printSourceError(scriptPath, source, sourceError);
        return 1;
    }
}

int commandCheck(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::fprintf(stderr, "[aethryn] check requires a .ae script\n");
        return 1;
    }
    const std::string scriptPath = args[0];
    std::string error;
    std::string source = readTextFile(scriptPath, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }
    source = expandIncludes(scriptPath, source, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }

    try {
        auto program = aethryn::parseSource(source);
        aethryn::World world;
        aethryn::Physics physics;
        aethryn::InputState input;
        aethryn::CameraState camera;
        aethryn::LightState light;
        aethryn::HudState hud;
        aethryn::SaveManager saves(".aethryn_saves");
        aethryn::NavGrid nav;
        aethryn::Interpreter interpreter(world, physics, input, camera, light, hud, saves, nav);
        interpreter.load(std::move(program));
        aethryn::Config config;
        interpreter.applyConfig(config);
        interpreter.loadFirstScene();

        const aethryn::Program* parsed = interpreter.program();
        std::printf("[aethryn] OK: %s\n", scriptPath.c_str());
        std::printf("  scenes:      %zu\n", parsed->scenes.size());
        std::printf("  prefabs:     %zu\n", parsed->prefabs.size());
        std::printf("  components:  %zu custom\n", parsed->components.size());
        std::printf("  functions:   %zu\n", parsed->functions.size());
        std::printf("  handlers:    %zu\n", parsed->handlers.size());
        std::printf("  entities:    %zu in first scene\n", world.aliveCount());
        return 0;
    } catch (const aethryn::SourceError& sourceError) {
        printSourceError(scriptPath, source, sourceError);
        return 1;
    }
}

void copyDirectory(const fs::path& from, const fs::path& to, std::string& error) {
    std::error_code ec;
    fs::create_directories(to, ec);
    if (ec) {
        error = "cannot create directory '" + to.string() + "': " + ec.message();
        return;
    }
    for (const auto& entry : fs::recursive_directory_iterator(from, ec)) {
        if (ec) {
            error = ec.message();
            return;
        }
        const fs::path relative = fs::relative(entry.path(), from, ec);
        if (ec) {
            error = ec.message();
            return;
        }
        const fs::path target = to / relative;
        if (entry.is_directory()) {
            fs::create_directories(target, ec);
        } else if (entry.is_regular_file()) {
            if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
            fs::copy_file(entry.path(), target, fs::copy_options::overwrite_existing, ec);
        }
        if (ec) {
            error = "cannot copy '" + entry.path().string() + "': " + ec.message();
            return;
        }
    }
}

int commandBuild(const std::vector<std::string>& args, const std::string& selfPath) {
    if (args.empty()) {
        std::fprintf(stderr, "[aethryn] build requires a .ae script\n");
        return 1;
    }
    std::string scriptPath = args[0];
    fs::path output;
    bool copyAssets = false;
    bool obfuscate = false;

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "-o" || arg == "--output") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] -o requires a path\n");
                return 1;
            }
            output = args[++i];
        } else if (arg == "--copy-assets") {
            copyAssets = true;
        } else if (arg == "--obfuscate") {
            obfuscate = true;
        } else {
            std::fprintf(stderr, "[aethryn] unknown build option '%s'\n", arg.c_str());
            return 1;
        }
    }

    if (output.empty()) {
        output = fs::path(scriptPath).stem();
    }
#if defined(_WIN32)
    if (!output.has_extension()) {
        output += ".exe";
    }
#endif

    std::string error;
    std::string source = readTextFile(scriptPath, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }
    source = expandIncludes(scriptPath, source, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }

    std::string payload = source;
    try {
        (void)aethryn::parseSource(source);
        if (obfuscate) {
            payload = minifySource(source);
            (void)aethryn::parseSource(payload);
            xorPayload(payload);
        }
    } catch (const aethryn::SourceError& sourceError) {
        printSourceError(scriptPath, obfuscate ? payload : source, sourceError);
        return 1;
    }

    std::error_code ec;
    if (output.has_parent_path()) {
        fs::create_directories(output.parent_path(), ec);
        if (ec) {
            std::fprintf(stderr, "[aethryn] cannot create output directory: %s\n", ec.message().c_str());
            return 1;
        }
    }

    const fs::path selfCanonical = fs::weakly_canonical(selfPath, ec);
    const fs::path outputCanonical = fs::weakly_canonical(output, ec);
    if (!ec && selfCanonical == outputCanonical) {
        std::fprintf(stderr, "[aethryn] refusing to overwrite the running engine executable\n");
        return 1;
    }
    ec.clear();
    const fs::path scriptCanonical = fs::weakly_canonical(scriptPath, ec);
    if (!ec && scriptCanonical == outputCanonical) {
        std::fprintf(stderr, "[aethryn] refusing to overwrite the source script\n");
        return 1;
    }

    fs::copy_file(selfPath, output, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        std::fprintf(stderr, "[aethryn] cannot copy engine executable: %s\n", ec.message().c_str());
        return 1;
    }

    std::ofstream out(output, std::ios::binary | std::ios::app);
    if (!out) {
        std::fprintf(stderr, "[aethryn] cannot open output '%s'\n", output.string().c_str());
        return 1;
    }
    out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    EmbeddedFooter footer{};
    std::memcpy(footer.magic, obfuscate ? kEmbeddedMagicObfuscated : kEmbeddedMagic, 8);
    footer.size = static_cast<uint64_t>(payload.size());
    out.write(reinterpret_cast<const char*>(&footer), sizeof(footer));
    out.close();
    if (!out.good()) {
        std::fprintf(stderr, "[aethryn] failed while writing '%s'\n", output.string().c_str());
        return 1;
    }

#if !defined(_WIN32)
    fs::permissions(output,
                    fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                    fs::perms::others_read | fs::perms::others_exec,
                    fs::perm_options::replace, ec);
#endif

    if (copyAssets) {
        const fs::path sourceAssets = fs::path(scriptPath).parent_path() / "assets";
        if (fs::exists(sourceAssets)) {
            const fs::path targetAssets = output.parent_path() / "assets";
            std::string copyError;
            copyDirectory(sourceAssets, targetAssets, copyError);
            if (!copyError.empty()) {
                std::fprintf(stderr, "[aethryn] asset copy warning: %s\n", copyError.c_str());
            } else {
                std::printf("[aethryn] assets copied to %s\n", targetAssets.string().c_str());
            }
        }
    }

    std::printf("[aethryn] built '%s' (%zu bytes of %sembedded script)\n",
                output.string().c_str(), payload.size(), obfuscate ? "obfuscated " : "");
    std::printf("[aethryn] run it with: %s\n", output.string().c_str());
    return 0;
}

int commandObfuscate(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::fprintf(stderr, "[aethryn] obfuscate requires a .ae script\n");
        return 1;
    }
    std::string inputPath = args[0];
    fs::path output;
    for (size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "-o" || args[i] == "--output") {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "[aethryn] -o requires a path\n");
                return 1;
            }
            output = args[++i];
        } else {
            std::fprintf(stderr, "[aethryn] unknown obfuscate option '%s'\n", args[i].c_str());
            return 1;
        }
    }
    if (output.empty()) {
        output = fs::path(inputPath).replace_extension(".obfuscated.ae");
    }

    std::string error;
    std::string source = readTextFile(inputPath, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }
    source = expandIncludes(inputPath, source, error);
    if (!error.empty()) {
        std::fprintf(stderr, "[aethryn] %s\n", error.c_str());
        return 1;
    }

    std::string minified;
    try {
        (void)aethryn::parseSource(source);
        minified = minifySource(source);
        (void)aethryn::parseSource(minified);
    } catch (const aethryn::SourceError& sourceError) {
        printSourceError(inputPath, source, sourceError);
        return 1;
    }

    std::error_code ec;
    if (output.has_parent_path()) {
        fs::create_directories(output.parent_path(), ec);
        if (ec) {
            std::fprintf(stderr, "[aethryn] cannot create output directory: %s\n", ec.message().c_str());
            return 1;
        }
    }
    std::ofstream out(output, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::fprintf(stderr, "[aethryn] cannot open output '%s'\n", output.string().c_str());
        return 1;
    }
    out.write(minified.data(), static_cast<std::streamsize>(minified.size()));
    out.close();
    if (!out.good()) {
        std::fprintf(stderr, "[aethryn] failed while writing '%s'\n", output.string().c_str());
        return 1;
    }
    std::printf("[aethryn] obfuscated '%s' -> '%s' (%zu -> %zu bytes)\n",
                inputPath.c_str(), output.string().c_str(), source.size(), minified.size());
    return 0;
}

int commandImport(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::fprintf(stderr, "[aethryn] import requires an input file or directory\n");
        return 1;
    }
    std::string input = args[0];
    fs::path output = "assets_imported";
    for (size_t i = 1; i < args.size(); ++i) {
        if ((args[i] == "-o" || args[i] == "--output") && i + 1 < args.size()) {
            output = args[++i];
        } else {
            std::fprintf(stderr, "[aethryn] unknown import option '%s'\n", args[i].c_str());
            return 1;
        }
    }

    std::string error;
    const fs::path inputPath(input);
    const std::string extension = inputPath.extension().string();
    const std::string outputExtension = output.extension().string();
    if (fs::is_regular_file(inputPath) && (extension == ".obj" || extension == ".OBJ") &&
        (outputExtension == ".aemesh" || outputExtension == ".AEMESH")) {
        if (!aethryn::importObjToAemesh(input, output.string(), error)) {
            std::fprintf(stderr, "[aethryn] import error: %s\n", error.c_str());
            return 1;
        }
        std::printf("[aethryn] imported %s -> %s\n", input.c_str(), output.string().c_str());
        return 0;
    }

    aethryn::ImportStats stats;
    if (!aethryn::importAssets(input, output.string(), stats, error)) {
        std::fprintf(stderr, "[aethryn] import error: %s\n", error.c_str());
        return 1;
    }
    std::printf("[aethryn] imported %d mesh(es), copied %d file(s) to %s\n",
                stats.meshes, stats.copied, output.string().c_str());
    return 0;
}

const char* kStarterScript = R"AETHYRN(
app "My Aethryn Game"

config {
    width: 1280
    height: 720
    vsync: true
    title: "My Aethryn Game"
    clear_color: rgb(0.07, 0.09, 0.14)
    gravity: vec3(0, -9.81, 0)
    ambient: 0.30
}

scene Main {
    camera: Camera {
        position: vec3(0, 4.5, 9)
        look_at: vec3(0, 1, 0)
        fov: 60
    }

    light: DirectionalLight {
        direction: vec3(-0.5, -1.0, -0.35)
        color: rgb(1.0, 0.95, 0.85)
        intensity: 1.0
    }

    entity Ground {
        Transform { position: vec3(0, -0.5, 0), scale: vec3(24, 1, 24) }
        Mesh { primitive: "cube", color: rgb(0.20, 0.28, 0.23) }
        Collider { shape: "box", size: vec3(1, 1, 1) }
    }

    entity Player {
        Transform { position: vec3(0, 4, 0) }
        Mesh { primitive: "sphere", color: rgb(0.20, 0.75, 1.0) }
        Rigidbody { type: "dynamic", mass: 1.0, restitution: 0.35, friction: 0.5 }
        Collider { shape: "sphere", radius: 0.5 }
    }
}

on start {
    print("AETHRYN: WASD — движение, Space — прыжок")
}

on update(dt) {
    let player = find("Player")
    if player == nil { return }
    let rb = player.get("Rigidbody")
    let transform = player.get("Transform")

    rb.velocity.x = 0
    rb.velocity.z = 0
    if input.key("W") { rb.velocity.z = -6.0 }
    if input.key("S") { rb.velocity.z = 6.0 }
    if input.key("A") { rb.velocity.x = -6.0 }
    if input.key("D") { rb.velocity.x = 6.0 }
    if input.pressed("Space") { rb.apply_impulse(vec3(0, 5.5, 0)) }

    camera.look_at(transform.position + vec3(0, 1.0, 0))
}
)AETHYRN";

int commandNew(const std::vector<std::string>& args, const std::string& selfPath) {
    if (args.empty()) {
        std::fprintf(stderr, "[aethryn] new requires a project directory\n");
        return 1;
    }
    const fs::path directory = args[0];
    std::error_code ec;
    if (fs::exists(directory)) {
        if (!fs::is_empty(directory, ec)) {
            std::fprintf(stderr, "[aethryn] directory '%s' already exists and is not empty\n", directory.string().c_str());
            return 1;
        }
    } else {
        fs::create_directories(directory, ec);
        if (ec) {
            std::fprintf(stderr, "[aethryn] cannot create directory: %s\n", ec.message().c_str());
            return 1;
        }
    }
    fs::create_directories(directory / "assets", ec);
    fs::create_directories(directory / ".vscode", ec);

    std::ofstream script(directory / "main.ae", std::ios::binary | std::ios::trunc);
    script << kStarterScript;
    script.close();

    std::ofstream settings(directory / ".vscode" / "settings.json", std::ios::binary | std::ios::trunc);
    settings << "{\n"
             << "  \"files.associations\": { \"*.ae\": \"aethryn\" },\n"
             << "  \"aethryn.executable\": \"" << jsonEscape(selfPath) << "\"\n"
             << "}\n";
    settings.close();

    std::ofstream tasks(directory / ".vscode" / "tasks.json", std::ios::binary | std::ios::trunc);
    tasks << R"JSON({
  "version": "2.0.0",
  "tasks": [
    {
      "label": "Aethryn: Run",
      "type": "shell",
      "command": "${config:aethryn.executable}",
      "args": ["run", "${workspaceFolder}/main.ae"],
      "group": "build",
      "problemMatcher": []
    },
    {
      "label": "Aethryn: Run (headless)",
      "type": "shell",
      "command": "${config:aethryn.executable}",
      "args": ["run", "${workspaceFolder}/main.ae", "--headless", "--frames", "120"],
      "problemMatcher": []
    },
    {
      "label": "Aethryn: Build standalone",
      "type": "shell",
      "command": "${config:aethryn.executable}",
      "args": ["build", "${workspaceFolder}/main.ae", "-o", "${workspaceFolder}/build/game", "--copy-assets"],
      "problemMatcher": []
    }
  ]
}
)JSON";
    tasks.close();

    std::ofstream readme(directory / "README.md", std::ios::binary | std::ios::trunc);
    readme << "# My Aethryn Game\n\n"
              "Откройте папку в VS Code и нажмите `Ctrl+Shift+B`, чтобы запустить игру.\n\n"
              "- `main.ae` — исходный код игры на языке AETHRYN.\n"
              "- `assets/` — модели, текстуры и другие ресурсы.\n"
              "- `.vscode/settings.json` — путь к движку `aethryn`.\n"
              "- `.vscode/tasks.json` — готовые задачи запуска и сборки.\n\n"
              "Если вы переместили движок, измените `aethryn.executable` в настройках.\n"
              "Подробная документация: `docs/` в репозитории AETHRYN.\n";
    readme.close();

    std::printf("[aethryn] project created: %s\n", directory.string().c_str());
    std::printf("[aethryn] engine path saved in .vscode/settings.json: %s\n", selfPath.c_str());
    std::printf("[aethryn] next: cd %s && aethryn run main.ae\n", directory.string().c_str());
    return 0;
}

int runEmbedded(const std::string& script, const std::string& selfPath, const std::vector<std::string>& args) {
    aethryn::RunOptions options;
    for (size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--headless") {
            options.headless = true;
        } else if (args[i] == "--verbose") {
            options.verbose = true;
        } else if (args[i] == "--frames" && i + 1 < args.size()) {
            options.maxFrames = std::max(0, std::atoi(args[++i].c_str()));
        } else if (args[i] == "--host") {
            options.netMode = "host";
        } else if (args[i] == "--join" && i + 1 < args.size()) {
            options.netMode = "client";
            options.netPeer = args[++i];
        } else if (args[i] == "--port" && i + 1 < args.size()) {
            options.netPort = std::max(1, std::min(65535, std::atoi(args[++i].c_str())));
        }
    }
    options.assetRoot = fs::path(selfPath).parent_path().string();
    try {
        auto program = aethryn::parseSource(script);
        return aethryn::runProgram(std::move(program), selfPath, options);
    } catch (const aethryn::SourceError& sourceError) {
        printSourceError("<embedded>", script, sourceError);
        return 1;
    }
}

} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);

    const std::string selfPath = selfExecutablePath(argv[0]);
    const std::string embeddedScript = readEmbeddedScript(selfPath);
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }

    if (!embeddedScript.empty()) {
        return runEmbedded(embeddedScript, selfPath, args);
    }

    if (args.empty()) {
        printUsage();
        return 0;
    }

    const std::string command = args[0];
    std::vector<std::string> rest(args.begin() + 1, args.end());

    try {
        if (command == "run") {
            return commandRun(rest, selfPath);
        }
        if (command == "check") {
            return commandCheck(rest);
        }
        if (command == "build") {
            return commandBuild(rest, selfPath);
        }
        if (command == "obfuscate") {
            return commandObfuscate(rest);
        }
        if (command == "import") {
            return commandImport(rest);
        }
        if (command == "new") {
            return commandNew(rest, selfPath);
        }
        if (command == "help" || command == "--help" || command == "-h") {
            printUsage();
            return 0;
        }
        if (command == "--version" || command == "-v") {
            std::printf("AETHRYN %s\n", kVersion);
            return 0;
        }
        std::fprintf(stderr, "[aethryn] unknown command '%s'\n\n", command.c_str());
        printUsage();
        return 1;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "[aethryn] fatal error: %s\n", error.what());
        return 1;
    }
}
