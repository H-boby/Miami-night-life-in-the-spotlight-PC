#include "engine/Config.hpp"
#include "engine/PlatformSDL.hpp"
#include "game/GameData.hpp"
#include "game/GameState.hpp"
#include <SDL2/SDL.h>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    miami::EngineConfig config;
    miami::GameData data;
    data.loadStrings("assets", config.language);
    data.loadDecodedWorld("assets");
    data.buildWorldDatabase();

    miami::GameState state;
    state.initNewGame(data);

    miami::PlatformSDL platform;
    if (!platform.init(config)) {
        return 1;
    }
    platform.loadSpriteManifest("assets");

    bool running = true;
    uint32_t lastMs = SDL_GetTicks();

    while (running) {
        uint32_t nowMs = SDL_GetTicks();
        float dt = static_cast<float>(nowMs - lastMs) / 1000.0f;
        if (dt > 0.05f) dt = 0.05f;
        lastMs = nowMs;

        platform.pollEvents(config, state, data, running);
        state.update(dt, platform.moveAxisX(), platform.moveAxisY(), data);
        platform.syncAudio(state);
        platform.render(config, state, data);
        platform.frameLimit(nowMs, config.targetFps);
    }

    platform.shutdown();
    return 0;
}
