#pragma once

#include <array>
#include <string>
#include <vector>

namespace aethryn {

class InputState {
public:
    static constexpr int KeyCount = 512;

    InputState();

    void newFrame();
    void setKey(int code, bool down);
    void setMouseButton(int button, bool down);
    void addMouseDelta(float dx, float dy);
    void setMousePosition(float x, float y);
    void requestMouseCapture(bool capture) { mouseCaptureRequested_ = capture; }
    bool mouseCaptureRequested() const { return mouseCaptureRequested_; }

    bool down(int code) const;
    bool pressed(int code) const;
    bool released(int code) const;
    bool mouseDown(int button) const;
    bool mousePressed(int button) const;

    float mouseX() const { return mouseX_; }
    float mouseY() const { return mouseY_; }
    float mouseDX() const { return mouseDX_; }
    float mouseDY() const { return mouseDY_; }

    std::vector<std::string> pressedKeyNames() const;
    std::vector<std::string> releasedKeyNames() const;

    static int keyCode(const std::string& name);
    static std::string keyName(int code);
    static int mouseButtonCode(const std::string& name);

private:
    std::array<bool, KeyCount> down_{};
    std::array<bool, KeyCount> previous_{};
    std::array<bool, 4> mouseDown_{};
    std::array<bool, 4> mousePrevious_{};
    float mouseX_ = 0.0f;
    float mouseY_ = 0.0f;
    float mouseDX_ = 0.0f;
    float mouseDY_ = 0.0f;
    bool mouseCaptureRequested_ = false;
};

} // namespace aethryn
