#include "engine/PlatformSDL.hpp"
#include "engine/SaveSystem.hpp"
#include "engine/JsonLite.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace miami {

namespace {
// Minimal 5x7 ASCII bitmap font (32..95) for self-contained crisp UI rendering
static const uint8_t kFont5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // '!'
    {0x00,0x07,0x00,0x07,0x00}, // '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
    {0x23,0x13,0x08,0x64,0x62}, // '%'
    {0x36,0x49,0x55,0x22,0x50}, // '&'
    {0x00,0x05,0x03,0x00,0x00}, // '''
    {0x00,0x1C,0x22,0x41,0x00}, // '('
    {0x00,0x41,0x22,0x1C,0x00}, // ')'
    {0x14,0x08,0x3E,0x08,0x14}, // '*'
    {0x08,0x08,0x3E,0x08,0x08}, // '+'
    {0x00,0x50,0x30,0x00,0x00}, // ','
    {0x08,0x08,0x08,0x08,0x08}, // '-'
    {0x00,0x60,0x60,0x00,0x00}, // '.'
    {0x20,0x10,0x08,0x04,0x02}, // '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // '0'
    {0x00,0x42,0x7F,0x40,0x00}, // '1'
    {0x42,0x61,0x51,0x49,0x46}, // '2'
    {0x21,0x41,0x45,0x4B,0x31}, // '3'
    {0x18,0x14,0x12,0x7F,0x10}, // '4'
    {0x27,0x45,0x45,0x45,0x39}, // '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // '6'
    {0x01,0x71,0x09,0x05,0x03}, // '7'
    {0x36,0x49,0x49,0x49,0x36}, // '8'
    {0x06,0x49,0x49,0x29,0x1E}, // '9'
    {0x00,0x36,0x36,0x00,0x00}, // ':'
    {0x00,0x56,0x36,0x00,0x00}, // ';'
    {0x08,0x14,0x22,0x41,0x00}, // '<'
    {0x14,0x14,0x14,0x14,0x14}, // '='
    {0x00,0x41,0x22,0x14,0x08}, // '>'
    {0x02,0x01,0x51,0x09,0x06}, // '?'
    {0x32,0x49,0x79,0x41,0x3E}, // '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // '['
    {0x02,0x04,0x08,0x10,0x20}, // '\'
    {0x00,0x41,0x41,0x7F,0x00}, // ']'
    {0x04,0x02,0x01,0x02,0x04}, // '^'
    {0x40,0x40,0x40,0x40,0x40}  // '_'
};
} // namespace

PlatformSDL::~PlatformSDL() {
    shutdown();
}

bool PlatformSDL::init(const EngineConfig& cfg) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        return false;
    }

    uint32_t flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (cfg.fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    window_ = SDL_CreateWindow(
        "Miami Nights: Life in the Spotlight - Native PC",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        cfg.windowWidth, cfg.windowHeight, flags
    );
    if (!window_) return false;

    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer_) return false;

    SDL_RenderSetLogicalSize(renderer_, 1280, 720);

    // Open first Xbox-compatible game controller if attached
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_) break;
        }
    }

    audio_.init("assets");
    return true;
}

void PlatformSDL::shutdown() {
    audio_.shutdown();
    if (controller_) { SDL_GameControllerClose(controller_); controller_ = nullptr; }
    for (auto& [k, atlas] : sprites_) {
        if (atlas.texture) SDL_DestroyTexture(atlas.texture);
    }
    sprites_.clear();
    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
    SDL_Quit();
}

void PlatformSDL::setWindowMode(EngineConfig& cfg, WindowMode mode) {
    cfg.applyWindowMode(mode);
    if (!window_) return;
    if (cfg.fullscreen) {
        SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        SDL_SetWindowFullscreen(window_, 0);
        SDL_SetWindowSize(window_, cfg.windowWidth, cfg.windowHeight);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
}

void PlatformSDL::playShutterSound() {
    audio_.playSfx("shutter_sound_32730");
}

void PlatformSDL::syncAudio(GameState& state) {
    if (!state.desiredAmbiance.empty()) {
        audio_.playAmbiance(state.desiredAmbiance);
    }
    for (const auto& sfx : state.pendingSfx) {
        audio_.playSfx(sfx);
    }
    state.pendingSfx.clear();
}

void PlatformSDL::pollEvents(const EngineConfig& cfg, GameState& state, const GameData& data, bool& running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            running = false;
            return;
        }
        if (ev.type == SDL_CONTROLLERDEVICEADDED && !controller_) {
            controller_ = SDL_GameControllerOpen(ev.cdevice.which);
        }
        if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            int sc = static_cast<int>(ev.key.keysym.scancode);
            if (state.screen == ScreenMode::Title) {
        drawSpriteModule("1_08", 0, 128, 40, 4);
                if (sc == SDL_SCANCODE_RETURN || sc == cfg.keys.interact) {
                    state.initNewGame(data);
                    state.screen = ScreenMode::CharacterCreate;
                    playShutterSound();
                } else if (sc == SDL_SCANCODE_L && SaveSystem::slotExists(1)) {
                    if (SaveSystem::loadSlot(1, state)) state.screen = ScreenMode::Playing;
                }
            } else if (state.screen == ScreenMode::CharacterCreate) {
                if (sc == SDL_SCANCODE_G) {
                    state.appearance.gender = (state.appearance.gender == "Male") ? "Female" : "Male";
                } else if (sc == SDL_SCANCODE_1) {
                    state.appearance.topColor = (state.appearance.topColor + 1) % 6;
                } else if (sc == SDL_SCANCODE_2) {
                    state.appearance.haircut = (state.appearance.haircut + 1) % 5;
                } else if (sc == SDL_SCANCODE_RETURN || sc == cfg.keys.interact) {
                    state.screen = ScreenMode::Playing;
                    state.desiredAmbiance = "SEQ_APARTMENT_LOOP";
                    playShutterSound();
                }
            } else if (state.screen == ScreenMode::Playing) {
                if (sc == cfg.keys.interact) {
                    state.interactNearest(data);
                } else if (sc == cfg.keys.phoneMenu) {
                    state.screen = ScreenMode::PhoneMenu;
                } else if (sc == cfg.keys.pause) {
                    state.screen = ScreenMode::PauseMenu;
                } else if (sc == cfg.keys.quickSave) {
                    if (SaveSystem::saveSlot(1, state)) state.setStatus("Saved to Slot 1!");
                }
            } else if (state.screen == ScreenMode::Dialogue) {
                if (sc == SDL_SCANCODE_1) state.performSocialAction(state.activeNpcId, SocialAction::Talk, data);
                else if (sc == SDL_SCANCODE_2) state.performSocialAction(state.activeNpcId, SocialAction::Compliment, data);
                else if (sc == SDL_SCANCODE_3) state.performSocialAction(state.activeNpcId, SocialAction::Joke, data);
                else if (sc == SDL_SCANCODE_4) state.performSocialAction(state.activeNpcId, SocialAction::Flirt, data);
                else if (sc == SDL_SCANCODE_5) state.performSocialAction(state.activeNpcId, SocialAction::Gift, data);
                else if (sc == cfg.keys.back || sc == cfg.keys.pause) state.screen = ScreenMode::Playing;
            } else if (state.screen == ScreenMode::ShopMenu) {
                if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) {
                    state.buyShopItem(sc - SDL_SCANCODE_1, data);
                } else if (sc == cfg.keys.back || sc == cfg.keys.pause) {
                    state.screen = ScreenMode::Playing;
                }
            } else if (state.screen == ScreenMode::PhoneMenu || state.screen == ScreenMode::PauseMenu) {
                if (sc == cfg.keys.back || sc == cfg.keys.pause || sc == cfg.keys.phoneMenu) {
                    state.screen = ScreenMode::Playing;
                } else if (state.screen == ScreenMode::PauseMenu && sc == SDL_SCANCODE_S) {
                    if (SaveSystem::saveSlot(1, state)) state.setStatus("Saved to Slot 1!");
                } else if (state.screen == ScreenMode::PauseMenu && sc == SDL_SCANCODE_Q) {
                    running = false;
                }
            }
        }
        if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            if (state.screen == ScreenMode::Playing) {
                // Convert logical 1280x720 coordinates -> 640x384 world coordinates (offset x=0, y=64)
                float wx = static_cast<float>(ev.button.x) * 0.5f;
                float wy = static_cast<float>(ev.button.y - 64) * 0.5f;
                state.targetX = wx;
                state.targetY = wy;
                state.hasClickTarget = true;
            }
        }
        if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            int btn = static_cast<int>(ev.cbutton.button);
            if (state.screen == ScreenMode::Title && btn == cfg.gamepad.interact) {
                state.initNewGame(data);
                state.screen = ScreenMode::CharacterCreate;
            } else if (state.screen == ScreenMode::CharacterCreate && btn == cfg.gamepad.interact) {
                state.screen = ScreenMode::Playing;
            } else if (state.screen == ScreenMode::Playing) {
                if (btn == cfg.gamepad.interact) state.interactNearest(data);
                else if (btn == cfg.gamepad.phoneMenu) state.screen = ScreenMode::PhoneMenu;
                else if (btn == cfg.gamepad.pause) state.screen = ScreenMode::PauseMenu;
            } else if (btn == cfg.gamepad.back) {
                state.screen = ScreenMode::Playing;
            }
        }
    }

    // Continuous WASD + Gamepad Left Stick polling
    const uint8_t* kb = SDL_GetKeyboardState(nullptr);
    axisX_ = 0.0f;
    axisY_ = 0.0f;
    if (kb[cfg.keys.moveLeft])  axisX_ -= 1.0f;
    if (kb[cfg.keys.moveRight]) axisX_ += 1.0f;
    if (kb[cfg.keys.moveUp])    axisY_ -= 1.0f;
    if (kb[cfg.keys.moveDown])  axisY_ += 1.0f;

    if (controller_) {
        float gx = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
        float gy = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
        if (std::fabs(gx) > cfg.gamepad.deadzone) axisX_ = gx;
        if (std::fabs(gy) > cfg.gamepad.deadzone) axisY_ = gy;
    }
}


bool PlatformSDL::loadAtlas(const std::string& key, const std::string& assetsDir, const std::vector<SpriteModRect>& mods) {
    std::string path = assetsDir + "/sprites/" + key + "/atlas.rgba";
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;

    uint32_t w = 0, h = 0;
    ifs.read(reinterpret_cast<char*>(&w), sizeof(w));
    ifs.read(reinterpret_cast<char*>(&h), sizeof(h));
    if (w == 0 || h == 0 || w > 4096 || h > 4096) return false;

    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);
    ifs.read(reinterpret_cast<char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    if (!ifs) return false;

    SDL_Texture* tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC,
                                         static_cast<int>(w), static_cast<int>(h));
    if (!tex) return false;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex, nullptr, pixels.data(), static_cast<int>(w) * 4);

    SpriteAtlas atlas;
    atlas.texture = tex;
    atlas.width = static_cast<int>(w);
    atlas.height = static_cast<int>(h);
    atlas.modules = mods;
    sprites_[key] = std::move(atlas);
    return true;
}

bool PlatformSDL::loadSpriteManifest(const std::string& assetsDir) {
    std::ifstream ifs(assetsDir + "/sprites/manifest.json");
    if (!ifs.is_open()) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    auto root = json::parse(ss.str());
    if (!root.isObject()) return false;

    // Load all decoded BSprite atlases from manifest.json
    for (const auto& [key, entry] : root.asObject()) {
        if (!entry.isObject()) continue;
        std::vector<SpriteModRect> mods;
        for (const auto& m : entry.get("modules").asArray()) {
            mods.push_back(SpriteModRect{
                m.get("x").asInt(), m.get("y").asInt(),
                m.get("w").asInt(), m.get("h").asInt()
            });
        }
        loadAtlas(key, assetsDir, mods);
    }
    return !sprites_.empty();
}

void PlatformSDL::drawSpriteModule(const std::string& key, int modIdx, int dstX, int dstY, int scale) {
    auto it = sprites_.find(key);
    if (it == sprites_.end() || !it->second.texture) return;
    if (modIdx < 0 || static_cast<size_t>(modIdx) >= it->second.modules.size()) return;
    const auto& m = it->second.modules[static_cast<size_t>(modIdx)];
    SDL_Rect src{m.x, m.y, m.w, m.h};
    SDL_Rect dst{dstX, dstY, m.w * scale, m.h * scale};
    SDL_RenderCopy(renderer_, it->second.texture, &src, &dst);
}

void PlatformSDL::drawRect(int x, int y, int w, int h, uint32_t rgba, bool filled) {
    SDL_SetRenderDrawColor(renderer_,
        static_cast<uint8_t>((rgba >> 24) & 0xFF),
        static_cast<uint8_t>((rgba >> 16) & 0xFF),
        static_cast<uint8_t>((rgba >> 8) & 0xFF),
        static_cast<uint8_t>(rgba & 0xFF));
    SDL_Rect rc{x, y, w, h};
    if (filled) SDL_RenderFillRect(renderer_, &rc);
    else SDL_RenderDrawRect(renderer_, &rc);
}

void PlatformSDL::drawText(int x, int y, const std::string& text, uint32_t rgba, int scale) {
    SDL_SetRenderDrawColor(renderer_,
        static_cast<uint8_t>((rgba >> 24) & 0xFF),
        static_cast<uint8_t>((rgba >> 16) & 0xFF),
        static_cast<uint8_t>((rgba >> 8) & 0xFF),
        static_cast<uint8_t>(rgba & 0xFF));
    int cx = x;
    for (char raw : text) {
        char c = static_cast<char>(std::toupper(static_cast<unsigned char>(raw)));
        if (c < 32 || c > 95) c = ' ';
        const uint8_t* glyph = kFont5x7[c - 32];
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = glyph[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    SDL_Rect px{cx + col * scale, y + row * scale, scale, scale};
                    SDL_RenderFillRect(renderer_, &px);
                }
            }
        }
        cx += 6 * scale;
    }
}

void PlatformSDL::render(const EngineConfig&, const GameState& state, const GameData& data) {
    drawRect(0, 0, 1280, 720, 0x100E1CFF);

    if (state.screen == ScreenMode::Title) {
        drawSpriteModule("1_08", 0, 128, 40, 4);
        drawRect(180, 120, 920, 440, 0x1E1833FF);
        drawRect(180, 120, 920, 440, 0xFF2E93FF, false);
        drawText(260, 180, "MIAMI NIGHTS: LIFE IN THE SPOTLIGHT", 0xFF2E93FF, 4);
        drawText(340, 260, "NATIVE PC PORT (C++17 / SDL2)", 0x00F5D4FF, 3);
        drawText(320, 360, "PRESS ENTER OR E TO START NEW GAME", 0xFFFFFFFF, 2);
        if (SaveSystem::slotExists(1)) {
            drawText(350, 410, "PRESS L TO LOAD SAVE SLOT 1", 0xFFE66DFF, 2);
        }
        SDL_RenderPresent(renderer_);
        return;
    }

    if (state.screen == ScreenMode::CharacterCreate) {
        drawRect(200, 100, 880, 520, 0x1B1A2EFF);
        drawText(260, 130, "CHARACTER CREATION", 0xFF2E93FF, 4);
        drawText(260, 220, "NAME: " + state.appearance.name, 0xFFFFFFFF, 3);
        drawText(260, 270, "GENDER (G): " + state.appearance.gender, 0x00F5D4FF, 3);
        drawText(260, 320, "TOP COLOR (1): #" + std::to_string(state.appearance.topColor), 0xFFE66DFF, 3);
        drawText(260, 370, "HAIRCUT (2): #" + std::to_string(state.appearance.haircut), 0xFFE66DFF, 3);
        drawText(260, 490, "PRESS ENTER OR E TO ARRIVE IN MIAMI", 0xFFFFFFFF, 2);
        SDL_RenderPresent(renderer_);
        return;
    }

    // Top HUD Bar
    const RoomDef* room = data.findRoom(state.currentRoomId);
    std::string roomTitle = room ? (room->stringIndex >= 0 ? data.str(room->stringIndex) : room->fallbackName) : state.currentRoomId;
    drawRect(0, 0, 1280, 64, 0x151226FF);
    drawText(20, 18, roomTitle, 0x00F5D4FF, 3);
    drawText(420, 18, "DAY " + std::to_string(state.day) + " " +
        std::to_string(state.hour) + ":" + (state.minute < 10 ? "0" : "") + std::to_string(state.minute), 0xFFFFFFFF, 2);
    drawText(720, 18, "$" + std::to_string(state.stats.money), 0x06D6A0FF, 3);
    drawText(900, 18, "ENG:" + std::to_string(state.stats.energy) + " HYG:" + std::to_string(state.stats.hygiene), 0xFFE66DFF, 2);

    // Room playfield (scaled 2x from 640x328 into 1280x656 below HUD)
    if (room) {
        drawRect(0, 64, 1280, 656, room->floorColor);
        drawRect(0, 64, 1280, 96, room->wallColor);
        for (const auto& obj : room->objects) {
            int ox = static_cast<int>(obj.x * 2.0f) - 22;
            int oy = 64 + static_cast<int>(obj.y * 1.6f) - 18;
            if (obj.targetRoom.empty() && sprites_.count("14_09")) {
                drawSpriteModule("14_09", 0, ox, oy - 12, 1);
            } else if (!obj.targetRoom.empty() && sprites_.count("8_00")) {
                drawSpriteModule("8_00", 0, ox + 8, oy, 2);
            } else {
                uint32_t col = obj.targetRoom.empty() ? 0x4ECDC4FF : 0xFF9F1CFF;
                drawRect(ox, oy, 44, 36, col);
            }
            std::string label = obj.stringIndex >= 0 ? data.str(obj.stringIndex) : obj.fallbackName;
            drawText(ox - 10, oy - 16, label, 0xFFFFFFFF, 1);
        }
    }

    // NPCs in current room
    for (const auto& npc : data.npcs()) {
        if (npc.homeRoom != state.currentRoomId) continue;
        int nx = static_cast<int>(npc.spawnX * 2.0f) - 16;
        int ny = 64 + static_cast<int>(npc.spawnY * 1.6f) - 24;
        if (sprites_.count("4_09")) {
            drawSpriteModule("4_09", 0, nx, ny, 3);
        } else {
            drawRect(nx, ny, 32, 48, npc.coatColor);
        }
        drawText(nx - 12, ny - 16, npc.name, 0xFFE66DFF, 2);
    }

    // Player character (original BSprite from 4_07 Male / 4_09 Female, fallback rect if missing)
    int px = static_cast<int>(state.playerX * 2.0f) - 16;
    int py = 64 + static_cast<int>(state.playerY * 1.6f) - 24;
    const std::string charKey = (state.appearance.gender == "Female") ? "4_09" : "4_07";
    if (sprites_.count(charKey)) {
        drawSpriteModule(charKey, 0, px, py, 3);
    } else {
        drawRect(px, py, 32, 48, 0xFF2E93FF);
    }
    drawText(px - 10, py - 18, state.appearance.name, 0xFFFFFFFF, 2);

    // Context prompt
    if (const NpcDef* nearNpc = state.findNearestNpc(data)) {
        drawRect(360, 650, 560, 44, 0x000000CC);
        drawText(390, 664, "[E / A] TALK TO " + nearNpc->name, 0x00F5D4FF, 2);
    } else if (const ObjectDef* nearObj = state.findNearestObject(data)) {
        std::string objName = nearObj->stringIndex >= 0 ? data.str(nearObj->stringIndex) : nearObj->fallbackName;
        drawRect(360, 650, 560, 44, 0x000000CC);
        drawText(390, 664, "[E / A] " + nearObj->actionLabel + ": " + objName, 0xFFE66DFF, 2);
    }

    // Status banner
    if (state.statusTimer > 0.0f && !state.statusBanner.empty()) {
        drawRect(180, 80, 920, 40, 0x000000CC);
        drawText(200, 92, state.statusBanner, 0xFFFFFFFF, 2);
    }

    // Dialogue overlay
    if (state.screen == ScreenMode::Dialogue) {
        drawRect(140, 420, 1000, 260, 0x151226EE);
        drawRect(140, 420, 1000, 260, 0xFF2E93FF, false);
        drawText(170, 445, state.activeDialogueSpeaker, 0x00F5D4FF, 3);
        drawText(170, 495, state.activeDialogueText, 0xFFFFFFFF, 2);
        drawText(170, 595, "[1] TALK  [2] COMPLIMENT  [3] JOKE  [4] FLIRT  [5] GIFT ($25)  [ESC] LEAVE", 0xFFE66DFF, 2);
    }

    // Phone / Stats & Missions overlay
    if (state.screen == ScreenMode::PhoneMenu) {
        drawRect(180, 90, 920, 540, 0x151226F2);
        drawRect(180, 90, 920, 540, 0x00F5D4FF, false);
        drawText(220, 115, "SMARTPHONE - STATS & MISSIONS", 0x00F5D4FF, 3);
        drawText(220, 165, "CHARISMA: " + std::to_string(state.stats.charisma) + "  FITNESS: " + std::to_string(state.stats.fitness) +
            "  CULTURE: " + std::to_string(state.stats.culture), 0xFFFFFFFF, 2);
        drawText(220, 200, "FRIENDS: " + std::to_string(state.countFriends()) + "  JETSET: " + std::to_string(state.stats.jetsetLevel), 0xFFFFFFFF, 2);
        int my = 260;
        for (const auto& m : data.missions()) {
            bool done = state.completedMissions.count(m.id) ? state.completedMissions.at(m.id) : false;
            drawText(220, my, std::string(done ? "[DONE] " : "[    ] ") + m.title, done ? 0x06D6A0FF : 0xFFE66DFF, 2);
            my += 45;
        }
    }

    // Shop / Closet Catalog overlay
    if (state.screen == ScreenMode::ShopMenu) {
        drawRect(180, 90, 920, 540, 0x151226F2);
        drawRect(180, 90, 920, 540, 0xFFE66DFF, false);
        drawText(220, 115, "MIAMI BOUTIQUE & CLOSET (PRESS 1-9 TO BUY, ESC BACK)", 0xFFE66DFF, 2);
        int sy = 165;
        for (int i = 0; i < 9 && static_cast<size_t>(i) < data.shopItems().size(); ++i) {
            const auto& item = data.shopItems()[static_cast<size_t>(i)];
            drawText(220, sy, "[" + std::to_string(i + 1) + "] " + item.name + "  $" + std::to_string(item.price), 0xFFFFFFFF, 2);
            sy += 44;
        }
    }

    // Pause overlay
    if (state.screen == ScreenMode::PauseMenu) {
        drawRect(340, 200, 600, 280, 0x151226F2);
        drawRect(340, 200, 600, 280, 0xFF2E93FF, false);
        drawText(460, 230, "PAUSED", 0xFF2E93FF, 4);
        drawText(410, 310, "[S] SAVE TO SLOT 1", 0xFFFFFFFF, 2);
        drawText(410, 355, "[ESC] RESUME", 0x00F5D4FF, 2);
        drawText(410, 400, "[Q] QUIT TO DESKTOP", 0xFF595EFF, 2);
    }

    SDL_RenderPresent(renderer_);
}

void PlatformSDL::frameLimit(uint32_t frameStartMs, int targetFps) {
    if (targetFps <= 0) return;
    uint32_t targetMs = 1000u / static_cast<uint32_t>(targetFps);
    uint32_t elapsed = SDL_GetTicks() - frameStartMs;
    if (elapsed < targetMs) {
        SDL_Delay(targetMs - elapsed);
    }
}

} // namespace miami
