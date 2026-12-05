#pragma once

#include "aethryn/common.hpp"

#include <memory>
#include <string>

namespace aethryn {

class World;
class InputState;

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(const Config& config, std::string& error);
    void shutdown();
    bool processEvents(InputState& input, MenuState& menu, bool& quit);
    void beginFrame(const Config& config);
    void render(World& world, const CameraState& camera, const LightState& light,
                const HudState& hud, const std::string& assetRoot, float ambient);
    void endFrame();
    void setTitle(const std::string& title);

    bool valid() const;
    int width() const;
    int height() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace aethryn
