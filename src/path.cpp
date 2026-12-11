#include "path.hpp"

#include <cctype>
#include <sstream>

#include "reader.hpp"

namespace sushi {

namespace {

std::vector<std::string> splitWords(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ' ' || c == '\t' || c == ',' || c == '\r') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool parseFloat(const std::string& s, float& v) {
    try { v = std::stof(s); return true; } catch (...) { return false; }
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(uint8_t(s[a]))) ++a;
    while (b > a && std::isspace(uint8_t(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

}  // namespace

FlyPath readPath(const std::string& text) {
    // split lines
    std::vector<std::string> lines;
    {
        std::string cur;
        for (char c : text) {
            if (c == '\n') { lines.push_back(cur); cur.clear(); }
            else cur.push_back(c);
        }
        lines.push_back(cur);
    }
    if (lines.empty() || trim(lines[0]) != "v1.0") throw Error("expected v1.0");

    // non-empty rows after the first
    std::vector<std::pair<size_t, std::string>> rows;
    for (size_t i = 1; i < lines.size(); ++i) {
        if (!trim(lines[i]).empty()) rows.emplace_back(i + 1, lines[i]);
    }
    size_t at = 0;
    auto row = [&](const std::vector<size_t>& want, std::vector<float>& out) -> bool {
        if (at >= rows.size()) return false;
        auto& [i, l] = rows[at];
        std::vector<std::string> words = splitWords(trim(l));
        std::vector<float> v;
        for (const auto& w : words) {
            float x;
            if (!parseFloat(w, x)) throw Error("expected numbers: " + l);
            v.push_back(x);
        }
        bool ok = false;
        for (size_t n : want) ok = ok || v.size() == n;
        if (!ok) throw Error("expected numbers: " + l);
        out = v;
        ++at;
        (void)i;
        return true;
    };

    FlyPath path;
    std::vector<float> v;
    if (!row({1}, v)) throw Error("truncated path");
    path.step = v[0];
    std::vector<float> a, q;
    while (row({5, 8}, a)) {
        if (!row({4, 5}, q)) throw Error("truncated path");
        PathFrame f;
        f.pos[0] = a[0]; f.pos[1] = a[1]; f.pos[2] = a[2];
        f.fov = a[3];
        int flagFromA = a[4] != 0.0f ? int(a[4]) : 0;
        int flagFromQ = q.size() > 4 ? int(q[4]) : 0;
        f.flag = flagFromA != 0 ? flagFromA : flagFromQ;
        if (a.size() > 5) { f.focus[0] = a[5]; }
        if (a.size() > 6) { f.focus[1] = a[6]; }
        if (a.size() > 7) { f.focus[2] = a[7]; }
        f.quat[0] = q[0]; f.quat[1] = q[1]; f.quat[2] = q[2]; f.quat[3] = q[3];
        path.frames.push_back(f);
    }
    return path;
}

float FlyPath::length() const {
    size_t n = 0;
    for (const auto& f : frames)
        if (f.flag == 0) ++n;
    return float(n) * step;
}

size_t FlyPath::sample(size_t moment) const {
    size_t seen = 0;
    for (size_t i = 0; i < frames.size(); ++i) {
        if (frames[i].flag != 0) continue;
        if (seen == moment) return i;
        ++seen;
    }
    return frames.empty() ? 0 : frames.size() - 1;
}

}  // namespace sushi
