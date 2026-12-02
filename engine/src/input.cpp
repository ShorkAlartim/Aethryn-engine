#include "aethryn/input.hpp"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace aethryn {

namespace {

std::string upper(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

} // namespace

InputState::InputState() = default;

void InputState::newFrame() {
    previous_ = down_;
    mousePrevious_ = mouseDown_;
    mouseDX_ = 0.0f;
    mouseDY_ = 0.0f;
}

void InputState::setKey(int code, bool down) {
    if (code >= 0 && code < KeyCount) {
        down_[static_cast<size_t>(code)] = down;
    }
}

void InputState::setMouseButton(int button, bool down) {
    if (button >= 0 && button < 4) {
        mouseDown_[static_cast<size_t>(button)] = down;
    }
}

void InputState::addMouseDelta(float dx, float dy) {
    mouseDX_ += dx;
    mouseDY_ += dy;
}

void InputState::setMousePosition(float x, float y) {
    mouseX_ = x;
    mouseY_ = y;
}

bool InputState::down(int code) const {
    return code >= 0 && code < KeyCount && down_[static_cast<size_t>(code)];
}

bool InputState::pressed(int code) const {
    return code >= 0 && code < KeyCount && down_[static_cast<size_t>(code)] &&
           !previous_[static_cast<size_t>(code)];
}

bool InputState::released(int code) const {
    return code >= 0 && code < KeyCount && !down_[static_cast<size_t>(code)] &&
           previous_[static_cast<size_t>(code)];
}

bool InputState::mouseDown(int button) const {
    return button >= 0 && button < 4 && mouseDown_[static_cast<size_t>(button)];
}

bool InputState::mousePressed(int button) const {
    return button >= 0 && button < 4 && mouseDown_[static_cast<size_t>(button)] &&
           !mousePrevious_[static_cast<size_t>(button)];
}

std::vector<std::string> InputState::pressedKeyNames() const {
    std::vector<std::string> result;
    for (int i = 0; i < KeyCount; ++i) {
        if (pressed(i)) {
            const std::string name = keyName(i);
            if (!name.empty()) {
                result.push_back(name);
            }
        }
    }
    return result;
}

std::vector<std::string> InputState::releasedKeyNames() const {
    std::vector<std::string> result;
    for (int i = 0; i < KeyCount; ++i) {
        if (released(i)) {
            const std::string name = keyName(i);
            if (!name.empty()) {
                result.push_back(name);
            }
        }
    }
    return result;
}

int InputState::keyCode(const std::string& name) {
    const std::string key = upper(name);
    if (key.size() == 1) {
        const char c = key[0];
        if (c >= 'A' && c <= 'Z') {
            return SDL_SCANCODE_A + (c - 'A');
        }
        if (c >= '0' && c <= '9') {
            return SDL_SCANCODE_0 + (c - '0');
        }
    }
    if (key == "SPACE" || key == "SPACEBAR") return SDL_SCANCODE_SPACE;
    if (key == "ESCAPE" || key == "ESC") return SDL_SCANCODE_ESCAPE;
    if (key == "ENTER" || key == "RETURN") return SDL_SCANCODE_RETURN;
    if (key == "TAB") return SDL_SCANCODE_TAB;
    if (key == "BACKSPACE") return SDL_SCANCODE_BACKSPACE;
    if (key == "SHIFT" || key == "LEFTSHIFT") return SDL_SCANCODE_LSHIFT;
    if (key == "RIGHTSHIFT") return SDL_SCANCODE_RSHIFT;
    if (key == "CTRL" || key == "CONTROL" || key == "LEFTCTRL") return SDL_SCANCODE_LCTRL;
    if (key == "RIGHTCTRL") return SDL_SCANCODE_RCTRL;
    if (key == "ALT" || key == "LEFTALT") return SDL_SCANCODE_LALT;
    if (key == "RIGHTALT") return SDL_SCANCODE_RALT;
    if (key == "LEFT" || key == "ARROWLEFT") return SDL_SCANCODE_LEFT;
    if (key == "RIGHT" || key == "ARROWRIGHT") return SDL_SCANCODE_RIGHT;
    if (key == "UP" || key == "ARROWUP") return SDL_SCANCODE_UP;
    if (key == "DOWN" || key == "ARROWDOWN") return SDL_SCANCODE_DOWN;
    if (key == "COMMA") return SDL_SCANCODE_COMMA;
    if (key == "PERIOD" || key == "DOT") return SDL_SCANCODE_PERIOD;
    if (key == "SLASH") return SDL_SCANCODE_SLASH;
    if (key == "BACKSLASH") return SDL_SCANCODE_BACKSLASH;
    if (key == "MINUS") return SDL_SCANCODE_MINUS;
    if (key == "EQUALS" || key == "PLUS") return SDL_SCANCODE_EQUALS;
    if (key == "GRAVE") return SDL_SCANCODE_GRAVE;
    if (key == "HOME") return SDL_SCANCODE_HOME;
    if (key == "END") return SDL_SCANCODE_END;
    if (key == "PAGEUP") return SDL_SCANCODE_PAGEUP;
    if (key == "PAGEDOWN") return SDL_SCANCODE_PAGEDOWN;
    if (key == "DELETE") return SDL_SCANCODE_DELETE;
    if (key == "INSERT") return SDL_SCANCODE_INSERT;
    if (key.size() >= 2 && key[0] == 'F') {
        const int number = std::atoi(key.c_str() + 1);
        if (number >= 1 && number <= 12) {
            return SDL_SCANCODE_F1 + (number - 1);
        }
    }
    return -1;
}

std::string InputState::keyName(int code) {
    if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z) {
        return std::string(1, static_cast<char>('A' + (code - SDL_SCANCODE_A)));
    }
    if (code >= SDL_SCANCODE_0 && code <= SDL_SCANCODE_9) {
        return std::string(1, static_cast<char>('0' + (code - SDL_SCANCODE_0)));
    }
    static const std::pair<int, const char*> names[] = {
        {SDL_SCANCODE_SPACE, "Space"},
        {SDL_SCANCODE_ESCAPE, "Escape"},
        {SDL_SCANCODE_RETURN, "Enter"},
        {SDL_SCANCODE_TAB, "Tab"},
        {SDL_SCANCODE_BACKSPACE, "Backspace"},
        {SDL_SCANCODE_LSHIFT, "Shift"},
        {SDL_SCANCODE_RSHIFT, "RightShift"},
        {SDL_SCANCODE_LCTRL, "Ctrl"},
        {SDL_SCANCODE_RCTRL, "RightCtrl"},
        {SDL_SCANCODE_LALT, "Alt"},
        {SDL_SCANCODE_RALT, "RightAlt"},
        {SDL_SCANCODE_LEFT, "Left"},
        {SDL_SCANCODE_RIGHT, "Right"},
        {SDL_SCANCODE_UP, "Up"},
        {SDL_SCANCODE_DOWN, "Down"},
        {SDL_SCANCODE_COMMA, "Comma"},
        {SDL_SCANCODE_PERIOD, "Period"},
        {SDL_SCANCODE_SLASH, "Slash"},
        {SDL_SCANCODE_BACKSLASH, "Backslash"},
        {SDL_SCANCODE_MINUS, "Minus"},
        {SDL_SCANCODE_EQUALS, "Equals"},
        {SDL_SCANCODE_GRAVE, "Grave"},
        {SDL_SCANCODE_HOME, "Home"},
        {SDL_SCANCODE_END, "End"},
        {SDL_SCANCODE_PAGEUP, "PageUp"},
        {SDL_SCANCODE_PAGEDOWN, "PageDown"},
        {SDL_SCANCODE_DELETE, "Delete"},
        {SDL_SCANCODE_INSERT, "Insert"},
    };
    for (const auto& [key, name] : names) {
        if (key == code) {
            return name;
        }
    }
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12) {
        return "F" + std::to_string(code - SDL_SCANCODE_F1 + 1);
    }
    return {};
}

int InputState::mouseButtonCode(const std::string& name) {
    const std::string key = upper(name);
    if (key == "LEFT" || key == "1") return 1;
    if (key == "MIDDLE" || key == "2") return 2;
    if (key == "RIGHT" || key == "3") return 3;
    return 0;
}

} // namespace aethryn
