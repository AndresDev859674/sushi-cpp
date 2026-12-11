#pragma once

#include <string>
#include <vector>

namespace sushi {

// Synchronized scene audio/music playback (SDL2_mixer).
class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    bool init(int sampleRate = 44100);   // init SDL_mixer
    void shutdown();

    // Find soundtrack: prefer `soundtrack` name; search dir/Audio, dir, data/Audio...
    bool loadMusic(const std::string& dir, const std::string& soundtrackName);  
    void play();        // start from beginning
    void pause();
    void resume();
    void stop();
    void restart();     // stop + play from start
    void seek(double seconds);   // best effort (Mix_SetMusicPosition; else restart)
    void setMuted(bool muted);
    bool muted() const { return muted_; }
    bool available() const { return music_ != nullptr; }
    bool playing() const;
    void setPaused(bool p);
    bool paused() const;

    bool muted_ = false;
    std::string musicPath_;

private:
    bool sdlMixerOpen_ = false;
    void* music_ = nullptr;   // Mix_Music*
};

}  // namespace sushi
