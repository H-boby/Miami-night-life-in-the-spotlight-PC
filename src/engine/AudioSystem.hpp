#pragma once
#include <SDL2/SDL.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace miami {

struct SoundBuffer {
    std::vector<int16_t> samples; // Stereo 44100Hz S16LSB
};

struct ActiveVoice {
    const SoundBuffer* buf = nullptr;
    size_t cursor = 0;
    bool loop = false;
    float volume = 1.0f;
};

class AudioSystem {
public:
    AudioSystem() = default;
    ~AudioSystem();

    bool init(const std::string& assetsDir);
    void shutdown();

    void playAmbiance(const std::string& strmName);
    void playSfx(const std::string& name);

    void setMasterVolume(float v);
    void setMusicVolume(float v);
    void setSfxVolume(float v);

    float masterVolume() const { return masterVol_; }
    float musicVolume() const { return musicVol_; }
    float sfxVolume() const { return sfxVol_; }

private:
    static void SDLCALL audioCallback(void* userdata, uint8_t* stream, int len);
    const SoundBuffer* loadWav(const std::string& path);

    SDL_AudioDeviceID dev_ = 0;
    SDL_AudioSpec devSpec_{};
    std::string assetsDir_;
    std::unordered_map<std::string, SoundBuffer> cache_;

    std::string currentAmbiance_;
    ActiveVoice ambianceVoice_;
    std::vector<ActiveVoice> sfxVoices_;

    float masterVol_ = 0.85f;
    float musicVol_  = 0.55f;
    float sfxVol_    = 0.90f;
};

} // namespace miami
