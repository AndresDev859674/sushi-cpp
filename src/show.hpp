#pragma once

#include <string>
#include <vector>

namespace sushi {

// Show logic: chapters, clock, fades, pause/seek, chapter selection.
// Mirrors sushi double-cross `Show`, without windowing.
class Show {
public:
    Show(std::vector<double> durations, std::vector<std::string> titles = {}, double fadeIn = 0.0, double fadeOut = 0.0);

    void advance(double nowSeconds);   // wall-clock
    void advanceBy(double dt);         // direct delta
    void go(size_t chapter);
    void setTime(double time);
    void togglePause();
    void setPaused(bool p) { paused_ = p; }
    bool paused() const { return paused_; }
    size_t chapter() const { return chapter_; }
    float time() const { return float(time_); }
    double duration() const;
    size_t chapters() const { return durations_.size(); }
    std::string title(size_t i) const;
    double totalDuration() const;
    // whether music must start over, once
    bool takeRestart();
    bool takeSeek();   // whether music position should re-sync
    double brightness() const;
    bool key(const std::string& name);   // shared keys; returns whether used

private:
    std::vector<double> durations_;
    std::vector<std::string> titles_;
    double fades_[2];
    size_t chapter_ = 0;
    double time_ = 0.0;
    double lastWall_ = -1.0;
    bool paused_ = false;
    bool restart_ = true;
    bool seek_ = false;
};

}  // namespace sushi
