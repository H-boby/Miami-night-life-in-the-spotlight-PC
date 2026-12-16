#pragma once
#include <cstdint>
#include <string>

namespace miami {

enum class WindowMode {
    Windowed720p,
    Windowed768p,
    Windowed1080p,
    Fullscreen1080p
};

enum class ActionInput {
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Interact,
    Back,
    PhoneMenu,
    Pause,
    ToggleMap,
    QuickSave
};

struct KeyBindings {
    // Default WASD + PC-friendly bindings (stored as SDL_Scancode integers)
    int moveUp    = 26; // SDL_SCANCODE_W
    int moveDown  = 22; // SDL_SCANCODE_S
    int moveLeft  = 4;  // SDL_SCANCODE_A
    int moveRight = 7;  // SDL_SCANCODE_D
    int interact  = 8;  // SDL_SCANCODE_E
    int back      = 42; // SDL_SCANCODE_BACKSPACE
    int phoneMenu = 43; // SDL_SCANCODE_TAB
    int pause     = 41; // SDL_SCANCODE_ESCAPE
    int toggleMap = 16; // SDL_SCANCODE_M
    int quickSave = 62; // SDL_SCANCODE_F5
};

struct GamepadBindings {
    // Default Xbox-compatible SDL_GameControllerButton indices
    int interact  = 0;  // SDL_CONTROLLER_BUTTON_A
    int back      = 1;  // SDL_CONTROLLER_BUTTON_B
    int phoneMenu = 3;  // SDL_CONTROLLER_BUTTON_Y
    int toggleMap = 2;  // SDL_CONTROLLER_BUTTON_X
    int pause     = 6;  // SDL_CONTROLLER_BUTTON_START
    float deadzone = 0.22f;
};

struct EngineConfig {
    WindowMode windowMode = WindowMode::Windowed720p;
    int windowWidth = 1280;
    int windowHeight = 720;
    bool fullscreen = false;
    int targetFps = 60;
    std::string language = "en"; // en, fr, es, de, it
    float masterVolume = 0.85f;
    KeyBindings keys;
    GamepadBindings gamepad;

    void applyWindowMode(WindowMode mode) {
        windowMode = mode;
        switch (mode) {
            case WindowMode::Windowed720p:
                windowWidth = 1280;
                windowHeight = 720;
                fullscreen = false;
                break;
            case WindowMode::Windowed768p:
                windowWidth = 1366;
                windowHeight = 768;
                fullscreen = false;
                break;
            case WindowMode::Windowed1080p:
                windowWidth = 1920;
                windowHeight = 1080;
                fullscreen = false;
                break;
            case WindowMode::Fullscreen1080p:
                windowWidth = 1920;
                windowHeight = 1080;
                fullscreen = true;
                break;
        }
    }
};

} // namespace miami
