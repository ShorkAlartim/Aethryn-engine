#include "aethryn/runtime.hpp"

#include "aethryn/errors.hpp"
#include "aethryn/input.hpp"
#include "aethryn/interpreter.hpp"
#include "aethryn/nav.hpp"
#include "aethryn/lexer.hpp"
#include "aethryn/parser.hpp"
#include "aethryn/physics.hpp"
#include "aethryn/renderer.hpp"
#include "aethryn/save.hpp"
#include "aethryn/world.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace aethryn {

std::unique_ptr<Program> parseSource(const std::string& source) {
    Lexer lexer(source);
    std::vector<Token> tokens = lexer.tokenize();
    Parser parser(std::move(tokens));
    return parser.parse();
}

namespace {

class Runtime {
public:
    Runtime(std::string scriptPath, RunOptions options)
        : scriptPath_(std::move(scriptPath)), options_(std::move(options)) {}

    int run(std::unique_ptr<Program> program) {
        assetRoot_ = options_.assetRoot;
        if (assetRoot_.empty()) {
            const std::filesystem::path path(scriptPath_);
            assetRoot_ = path.has_parent_path() ? path.parent_path().string() : ".";
        }

        physics_.assetRoot = assetRoot_;

        const std::filesystem::path scriptDirectory = [&]() {
            const std::filesystem::path path(scriptPath_);
            return path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
        }();
        saves_.setDirectory((scriptDirectory / ".aethryn_saves").string());

        Interpreter interpreter(world_, physics_, input_, camera_, light_, hud_, saves_, nav_);
        interpreter.setNetOptions(options_.netMode, options_.netPeer, options_.netPort);

        try {
            interpreter.load(std::move(program));
            interpreter.applyConfig(config_);
        } catch (const SourceError& error) {
            std::fprintf(stderr, "[aethryn] %s\n", error.what());
            return 1;
        }

        physics_.gravity = config_.gravity;

        if (!options_.headless) {
            std::string error;
            if (!renderer_.init(config_, error)) {
                std::fprintf(stderr, "[aethryn] renderer error: %s\n", error.c_str());
                return 1;
            }
            renderer_.setTitle(config_.title);
            std::printf("[aethryn] %s (%dx%d, OpenGL/sokol_gfx)\n", config_.title.c_str(),
                        renderer_.width(), renderer_.height());
        }

        try {
            interpreter.loadFirstScene();
            interpreter.dispatchStart();
        } catch (const SourceError& error) {
            std::fprintf(stderr, "[aethryn] startup error: %s\n", error.what());
            renderer_.shutdown();
            return 1;
        }

        const int exitCode = options_.headless ? runHeadless(interpreter) : runWindowed(interpreter);
        if (!options_.headless) {
            interpreter.dispatchCustom("quit", {});
            renderer_.shutdown();
        }
        return exitCode;
    }

private:
    static constexpr double kFixedStep = 1.0 / 60.0;

    int runHeadless(Interpreter& interpreter) {
        const int frames = options_.maxFrames > 0 ? options_.maxFrames : 300;
        std::printf("[aethryn] headless run: %s, %d frame(s)\n", scriptPath_.c_str(), frames);

        for (int i = 0; i < frames; ++i) {
            if (interpreter.quitRequested()) break;
            interpreter.dispatchUpdate(kFixedStep);
            if (interpreter.quitRequested()) break;

            std::vector<CollisionEvent> events;
            physics_.step(world_, kFixedStep, events);
            for (const CollisionEvent& event : events) {
                interpreter.dispatchCollision(event.a, event.b, event.trigger);
            }
            world_.sweep();
        }

        std::printf("[aethryn] headless finished: %d frame(s), %.2fs, %zu entities, %zu script error(s)\n",
                    interpreter.frame(), interpreter.elapsed(), world_.aliveCount(), interpreter.errorCount());
        return interpreter.hadError() ? 1 : 0;
    }

    int runWindowed(Interpreter& interpreter) {
        bool quit = false;
        bool frameLimitReached = false;
        double accumulator = 0.0;
        auto previousTime = std::chrono::steady_clock::now();
        auto lastStatsTime = previousTime;
        int statsFrames = 0;

        while (!quit && !interpreter.quitRequested()) {
            input_.newFrame();
            if (!renderer_.processEvents(input_, hud_.menu, quit)) break;
            if (quit) break;

            if (!hud_.menu.visible) {
                for (const std::string& key : input_.pressedKeyNames()) {
                    interpreter.dispatchKey(key);
                    if (interpreter.quitRequested()) {
                        quit = true;
                        break;
                    }
                }
            }
            if (quit) break;

            const auto now = std::chrono::steady_clock::now();
            const double frameTime = std::chrono::duration<double>(now - previousTime).count();
            previousTime = now;
            accumulator += std::min(frameTime, 0.10);

            int steps = 0;
            while (accumulator >= kFixedStep && steps < 5) {
                interpreter.dispatchUpdate(kFixedStep);
                if (interpreter.quitRequested()) {
                    quit = true;
                    break;
                }

                std::vector<CollisionEvent> events;
                physics_.step(world_, kFixedStep, events);
                for (const CollisionEvent& event : events) {
                    interpreter.dispatchCollision(event.a, event.b, event.trigger);
                }
                world_.sweep();

                accumulator -= kFixedStep;
                ++steps;
                if (options_.maxFrames > 0 && interpreter.frame() >= options_.maxFrames) {
                    frameLimitReached = true;
                    quit = true;
                    break;
                }
            }
            if (quit) break;

            renderer_.render(world_, camera_, light_, hud_, assetRoot_, config_.ambient);

            ++statsFrames;
            const double statsInterval = std::chrono::duration<double>(now - lastStatsTime).count();
            if (statsInterval >= 1.0) {
                const double fps = static_cast<double>(statsFrames) / statsInterval;
                if (config_.showStats) {
                    char title[256];
                    std::snprintf(title, sizeof(title), "%s | %.0f FPS | %zu entities",
                                  config_.title.c_str(), fps, world_.aliveCount());
                    renderer_.setTitle(title);
                }
                if (options_.verbose) {
                    std::printf("[aethryn] %.1f FPS, frame %d, %zu entities, %zu errors\n",
                                fps, interpreter.frame(), world_.aliveCount(), interpreter.errorCount());
                }
                statsFrames = 0;
                lastStatsTime = now;
            }
        }

        if (frameLimitReached && options_.verbose) {
            std::printf("[aethryn] frame limit reached (%d)\n", options_.maxFrames);
        }
        return interpreter.hadError() ? 1 : 0;
    }

    std::string scriptPath_;
    RunOptions options_;
    Config config_;
    World world_;
    Physics physics_;
    InputState input_;
    CameraState camera_;
    LightState light_;
    HudState hud_;
    SaveManager saves_;
    NavGrid nav_;
    Renderer renderer_;
    std::string assetRoot_;
};

} // namespace

int runProgram(std::unique_ptr<Program> program, const std::string& scriptPath,
               const RunOptions& options) {
    Runtime runtime(scriptPath, options);
    return runtime.run(std::move(program));
}

} // namespace aethryn
