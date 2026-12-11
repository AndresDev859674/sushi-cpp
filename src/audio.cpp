#include "audio.hpp"

#include <SDL.h>
#include <SDL_mixer.h>

#include <cctype>
#include <cstdio>
#include <filesystem>

namespace sushi {

namespace {
std::string lowerExt(std::string s) { for (char& c : s) c = char(std::tolower(uint8_t(c))); return s; }
}

Audio::Audio() = default;
Audio::~Audio() { shutdown(); }

bool Audio::init(int sampleRate) {
    if (sdlMixerOpen_) return true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        std::fprintf(stderr, "audio: SDL_InitSubSystem: %s\n", SDL_GetError());
        return false;
    }
    int flags = MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_WAVPACK | MIX_INIT_FLAC | MIX_INIT_MOD;
    int got = Mix_Init(flags);
    // MP3 support varies; WAV music works regardless.
    if (Mix_OpenAudio(sampleRate, AUDIO_S16SYS, 2, 2048) != 0) {
        std::fprintf(stderr, "audio: Mix_OpenAudio: %s\n", Mix_GetError());
        return false;
    }
    (void)got;
    sdlMixerOpen_ = true;
    return true;
}

void Audio::shutdown() {
    stop();
    if (music_) { Mix_FreeMusic(static_cast<Mix_Music*>(music_)); music_ = nullptr; }
    if (sdlMixerOpen_) { Mix_CloseAudio(); Mix_Quit(); sdlMixerOpen_ = false; }
}

bool Audio::loadMusic(const std::string& dir, const std::string& soundtrackName) {
    namespace fs = std::filesystem;
    std::string name = soundtrackName.empty() ? "SceneIntro.mp3" : soundtrackName;
    std::vector<std::string> candidates;
    fs::path d(dir);
    candidates.push_back((d / "Audio" / name).string());
    candidates.push_back((d / name).string());
    // other common soundtrack names
    if (name == "SceneIntro.mp3") {
        candidates.push_back((d / "Audio" / "SceneIntro.wav").string());
        candidates.push_back((d / "Audio" / "SceneIntro.ogg").string());
        candidates.push_back((d / "Audio" / "AnimusicIntro.mp3").string());
    }
    candidates.push_back((d.parent_path() / "Audio" / name).string());
    // scan Audio dir for first audio file
    std::error_code ec;
    fs::path audioDir = d / "Audio";
    if (fs::is_directory(audioDir, ec)) {
        for (const auto& entry : fs::directory_iterator(audioDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string ext = lowerExt(entry.path().extension().string());
            if (ext == ".mp3" || ext == ".wav" || ext == ".ogg" || ext == ".flac" || ext == ".mod" || ext == ".xm" || ext == ".it") {
                candidates.push_back(entry.path().string());
                break;
            }
        }
    }

    for (const auto& c : candidates) {
        if (!fs::exists(c, ec)) continue;
        if (music_) { Mix_FreeMusic(static_cast<Mix_Music*>(music_)); music_ = nullptr; }
        Mix_Music* m = Mix_LoadMUS(c.c_str());
        if (!m) { std::fprintf(stderr, "audio: cannot load %s: %s\n", c.c_str(), Mix_GetError()); continue; }
        music_ = m;
        musicPath_ = c;
        return true;
    }
    std::fprintf(stderr, "audio: no soundtrack found beside %s (tried %zu candidates)\n", dir.c_str(), candidates.size());
    return false;
}

void Audio::play() { restart(); }

void Audio::restart() {
    if (!music_ || muted_) return;
    Mix_HaltMusic();
    Mix_PlayMusic(static_cast<Mix_Music*>(music_), 1);   // play once per chapter restart
}

void Audio::pause() { if (music_) Mix_PauseMusic(); }
void Audio::resume() { if (music_) Mix_ResumeMusic(); }
void Audio::stop() { Mix_HaltMusic(); }

void Audio::seek(double seconds) {
    if (!music_ || muted_) return;
    if (seconds < 0.0) seconds = 0.0;
    if (Mix_SetMusicPosition(seconds) == -1) {
        // best effort fallback
        Mix_HaltMusic();
        Mix_PlayMusic(static_cast<Mix_Music*>(music_), 1);
    }
}

void Audio::setMuted(bool muted) {
    muted_ = muted;
    if (muted_) pause(); else resume();
}

bool Audio::playing() const { return music_ && Mix_PlayingMusic() == 1 && Mix_PausedMusic() == 0; }
void Audio::setPaused(bool p) { if (p) pause(); else resume(); }
bool Audio::paused() const { return Mix_PausedMusic() == 1; }

}  // namespace sushi
