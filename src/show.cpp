#include "show.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sushi {

Show::Show(std::vector<double> durations, std::vector<std::string> titles, double fadeIn, double fadeOut)
    : durations_(std::move(durations)), titles_(std::move(titles)) {
    if (durations_.empty()) durations_.push_back(1.0);
    fades_[0] = fadeIn;
    fades_[1] = fadeOut;
}

double Show::duration() const { return durations_[chapter_]; }

std::string Show::title(size_t i) const {
    if (i < titles_.size() && !titles_[i].empty()) return titles_[i];
    return "Chapter " + std::to_string(i + 1);
}

double Show::totalDuration() const {
    double t = 0; for (double d : durations_) t += d; return t;
}

void Show::advance(double now) {
    double dt = lastWall_ >= 0.0 ? now - lastWall_ : 0.0;
    if (dt < 0.0) dt = 0.0;
    if (dt > 1.0) dt = 1.0;
    lastWall_ = now;
    if (paused_) return;
    time_ += dt;
    if (time_ >= duration()) go((chapter_ + 1) % durations_.size());
}

void Show::advanceBy(double dt) {
    if (paused_) return;
    time_ += dt;
    if (time_ >= duration()) go((chapter_ + 1) % durations_.size());
}

void Show::go(size_t chapter) {
    chapter_ = chapter < durations_.size() ? chapter : durations_.size() - 1;
    time_ = 0.0;
    restart_ = true;
}

void Show::setTime(double time) {
    double maxT = std::max(0.0, duration() - 0.1);
    time_ = std::clamp(time, 0.0, maxT);
    restart_ = true;
    seek_ = true;
}

void Show::togglePause() { paused_ = !paused_; }

bool Show::takeRestart() { bool v = restart_; restart_ = false; return v; }
bool Show::takeSeek() { bool v = seek_; seek_ = false; return v; }

double Show::brightness() const {
    double left = duration() - time_;
    double shown = std::min(time_ / std::max(fades_[0], 1e-9), left / std::max(fades_[1], 1e-9));
    return std::clamp(shown, 0.0, 1.0);
}

bool Show::key(const std::string& k) {
    if (k == " " || k == "Space") { paused_ = !paused_; }
    else if (k == "ArrowLeft" || k == "Left") setTime(time_ - 5.0);
    else if (k == "ArrowRight" || k == "Right") setTime(time_ + 5.0);
    else if (k == "Home") go(0);
    else if (k == "M" || k == "m") { /* mute handled by caller */ }
    else {
        // number keys switch chapters (1-based)
        if (k.size() == 1 && k[0] >= '1' && k[0] <= '9') {
            size_t n = size_t(k[0] - '0');
            if (n >= 1 && n <= durations_.size()) { go(n - 1); return true; }
        }
        return false;
    }
    return true;
}

}  // namespace sushi
