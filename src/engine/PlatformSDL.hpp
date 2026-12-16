#pragma once
#include "engine/Config.hpp"
#include "engine/AudioSystem.hpp"
#include "game/GameData.hpp"
#include "game/GameState.hpp"
#include <SDL2/SDL.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace miami {

struct SpriteModRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct SpriteAtlas {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    std::vector<SpriteModRect> modules;
};

class PlatformSDL {
public:
    PlatformSDL() = default;
    ~PlatformSDL();

    bool init(const EngineConfig& cfg);
    void shutdown();

    void setWindowMode(EngineConfig& cfg, WindowMode mode);
    void pollEvents(const EngineConfig& cfg, GameState& state, const GameData& data, bool& running);
    void render(const EngineConfig& cfg, const GameState& state, const GameData& data);
    void playShutterSound();
    void syncAudio(GameState& state);
    void frameLimit(uint32_t frameStartMs, int targetFps);

    bool loadSpriteManifest(const std::string& assetsDir);

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_GameController* controller_ = nullptr;
    AudioSystem audio_;

    std::unordered_map<std::string, SpriteAtlas> sprites_;

    float axisX_ = 0.0f;
    float axisY_ = 0.0f;

    bool loadAtlas(const std::string& key, const std::string& assetsDir, const std::vector<SpriteModRect>& mods);
    void drawSpriteModule(const std::string& key, int modIdx, int dstX, int dstY, int scale = 2);
    void drawRect(int x, int y, int w, int h, uint32_t rgba, bool filled = true);
    void drawText(int x, int y, const std::string& text, uint32_t rgba, int scale = 2);

public:
    float moveAxisX() const { return axisX_; }
    float moveAxisY() const { return axisY_; }
};

} // namespace miami
