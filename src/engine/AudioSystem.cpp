#include "engine/AudioSystem.hpp"
#include <algorithm>
#include <cstring>

namespace miami {

AudioSystem::~AudioSystem() {
    shutdown();
}

bool AudioSystem::init(const std::string& assetsDir) {
    assetsDir_ = assetsDir;
    SDL_AudioSpec want{};
    want.freq = 44100;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
    want.samples = 1024;
    want.callback = &AudioSystem::audioCallback;
    want.userdata = this;

    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &devSpec_, 0);
    if (dev_ == 0) return false;
    SDL_PauseAudioDevice(dev_, 0);
    return true;
}

void AudioSystem::shutdown() {
    if (dev_ != 0) {
        SDL_LockAudioDevice(dev_);
        ambianceVoice_ = ActiveVoice{};
        sfxVoices_.clear();
        SDL_UnlockAudioDevice(dev_);
        SDL_CloseAudioDevice(dev_);
        dev_ = 0;
    }
    cache_.clear();
}

const SoundBuffer* AudioSystem::loadWav(const std::string& path) {
    auto it = cache_.find(path);
    if (it != cache_.end()) return &it->second;

    SDL_AudioSpec spec{};
    uint8_t* wavBuf = nullptr;
    uint32_t wavLen = 0;
    if (!SDL_LoadWAV(path.c_str(), &spec, &wavBuf, &wavLen)) {
        return nullptr;
    }

    SDL_AudioCVT cvt{};
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                          AUDIO_S16LSB, 2, 44100) < 0) {
        SDL_FreeWAV(wavBuf);
        return nullptr;
    }

    std::vector<uint8_t> work(static_cast<size_t>(wavLen) * static_cast<size_t>(std::max(1, cvt.len_mult)));
    std::memcpy(work.data(), wavBuf, wavLen);
    cvt.buf = work.data();
    cvt.len = static_cast<int>(wavLen);
    SDL_FreeWAV(wavBuf);

    if (cvt.needed) {
        if (SDL_ConvertAudio(&cvt) < 0) return nullptr;
    }

    SoundBuffer sb;
    size_t sampleCount = static_cast<size_t>(cvt.len_cvt) / sizeof(int16_t);
    sb.samples.resize(sampleCount);
    std::memcpy(sb.samples.data(), cvt.buf, static_cast<size_t>(cvt.len_cvt));

    auto [inserted, _] = cache_.emplace(path, std::move(sb));
    return &inserted->second;
}

void AudioSystem::playAmbiance(const std::string& strmName) {
    if (dev_ == 0 || strmName.empty() || strmName == currentAmbiance_) return;
    const SoundBuffer* buf = loadWav(assetsDir_ + "/audio/music/" + strmName + ".wav");
    if (!buf) buf = loadWav(assetsDir_ + "/audio/strm/" + strmName + ".wav");
    if (!buf) return;

    currentAmbiance_ = strmName;
    SDL_LockAudioDevice(dev_);
    ambianceVoice_.buf = buf;
    ambianceVoice_.cursor = 0;
    ambianceVoice_.loop = true;
    ambianceVoice_.volume = 1.0f;
    SDL_UnlockAudioDevice(dev_);
}

void AudioSystem::playSfx(const std::string& name) {
    if (dev_ == 0 || name.empty()) return;
    const SoundBuffer* buf = loadWav(assetsDir_ + "/audio/strm/" + name + ".wav");
    if (!buf) buf = loadWav(assetsDir_ + "/audio/sfx/" + name + ".wav");
    if (!buf) buf = loadWav(assetsDir_ + "/audio/" + name + ".wav");
    if (!buf) return;

    SDL_LockAudioDevice(dev_);
    if (sfxVoices_.size() < 16) {
        sfxVoices_.push_back(ActiveVoice{buf, 0, false, 1.0f});
    }
    SDL_UnlockAudioDevice(dev_);
}

void AudioSystem::setMasterVolume(float v) { masterVol_ = std::max(0.0f, std::min(1.0f, v)); }
void AudioSystem::setMusicVolume(float v)  { musicVol_  = std::max(0.0f, std::min(1.0f, v)); }
void AudioSystem::setSfxVolume(float v)    { sfxVol_    = std::max(0.0f, std::min(1.0f, v)); }

void SDLCALL AudioSystem::audioCallback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<AudioSystem*>(userdata);
    int16_t* out = reinterpret_cast<int16_t*>(stream);
    size_t outSamples = static_cast<size_t>(len) / sizeof(int16_t);
    std::memset(stream, 0, static_cast<size_t>(len));

    auto mixVoice = [&](ActiveVoice& v, float gain) {
        if (!v.buf || v.buf->samples.empty()) return;
        const auto& src = v.buf->samples;
        for (size_t i = 0; i < outSamples; ++i) {
            if (v.cursor >= src.size()) {
                if (v.loop) v.cursor = 0;
                else break;
            }
            int32_t mixed = static_cast<int32_t>(out[i]) + static_cast<int32_t>(src[v.cursor] * gain);
            out[i] = static_cast<int16_t>(std::max(-32768, std::min(32767, mixed)));
            ++v.cursor;
        }
    };

    mixVoice(self->ambianceVoice_, self->masterVol_ * self->musicVol_ * self->ambianceVoice_.volume);
    for (auto& sv : self->sfxVoices_) {
        mixVoice(sv, self->masterVol_ * self->sfxVol_ * sv.volume);
    }
    self->sfxVoices_.erase(
        std::remove_if(self->sfxVoices_.begin(), self->sfxVoices_.end(),
                       [](const ActiveVoice& v) { return !v.buf || (!v.loop && v.cursor >= v.buf->samples.size()); }),
        self->sfxVoices_.end());
}

} // namespace miami
