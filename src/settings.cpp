#include "settings.hpp"

#include <algorithm>
#include <cctype>

#include "reader.hpp"

namespace sushi {

namespace {

// Words, where quotes and parentheses keep several together. Quoted ones start with '"'.
std::vector<std::string> words(const std::string& line) {
    std::vector<std::string> out;
    std::string word;
    bool quoted = false;
    int depth = 0;
    for (char c : line) {
        if (c == '"' && depth == 0) {
            if (quoted) { out.push_back(word); word.clear(); }
            else word.push_back('"');  // quoted tokens start with '"'
            quoted = !quoted;
        } else if (quoted) word.push_back(c);
        else if (std::isspace(uint8_t(c)) && depth == 0) {
            if (!word.empty()) { out.push_back(word); word.clear(); }
        } else {
            if (c == '(') ++depth;
            if (c == ')') --depth;
            word.push_back(c);
        }
    }
    if (!word.empty()) out.push_back(word);
    return out;
}

std::string title(std::string text) {
    // trim
    size_t a = text.find_first_not_of(" \t");
    size_t b = text.find_last_not_of(" \t");
    if (a == std::string::npos) return "";
    text = text.substr(a, b - a + 1);
    bool anyLower = false;
    for (char c : text) if (std::islower(uint8_t(c))) anyLower = true;
    if (anyLower) return text;
    std::string out;
    bool first = true;
    for (char c : text) {
        if (first) { out.push_back(char(std::toupper(uint8_t(c)))); first = false; }
        else out.push_back(char(std::tolower(uint8_t(c))));
    }
    return out;
}

std::string stem(const std::string& file) {
    size_t dot = file.rfind('.');
    return dot == std::string::npos ? file : file.substr(0, dot);
}

// Name("value").
bool option(const std::string& word, const std::string& name, std::string& value) {
    if (word.rfind(name, 0) != 0) return false;
    std::string rest = word.substr(name.size());
    // trim
    size_t a = rest.find_first_not_of(" \t");
    if (a == std::string::npos) return false;
    rest = rest.substr(a);
    if (rest.empty() || rest[0] != '(') return false;
    if (rest.back() != ')') return false;
    std::string inner = rest.substr(1, rest.size() - 2);
    // trim
    a = inner.find_first_not_of(" \t\"");
    size_t z = inner.find_last_not_of(" \t\"");
    value = a == std::string::npos ? "" : inner.substr(a, z - a + 1);
    return true;
}

float number(const std::vector<std::pair<std::string, std::string>>& lines, const std::string& key, float or_) {
    for (const auto& l : lines)
        if (l.first == key) {
            std::string v = l.second;
            size_t sp = v.find_first_of(" \t");
            if (sp != std::string::npos) v = v.substr(0, sp);
            try { return std::stof(v); } catch (...) { throw Error("Sushi2.ini: bad " + key); }
        }
    return or_;
}

}  // namespace

Settings parseSettings(const std::string& in) {
    // strip block comments
    std::string plain;
    size_t rest0 = 0;
    {
        std::string rest = in;
        std::string acc;
        while (true) {
            size_t i = rest.find("/*");
            if (i == std::string::npos) { acc += rest; break; }
            acc += rest.substr(0, i);
            size_t j = rest.find("*/", i + 2);
            if (j == std::string::npos) { rest = ""; break; }
            rest = rest.substr(j + 2);
        }
        plain = acc;
        (void)rest0;
    }

    std::vector<std::pair<std::string, std::string>> lines;
    {
        std::string cur;
        std::vector<std::string> rawLines;
        for (char c : plain) {
            if (c == '\n') { rawLines.push_back(cur); cur.clear(); }
            else if (c != '\r') cur.push_back(c);
        }
        rawLines.push_back(cur);
        for (auto& l : rawLines) {
            // strip // comments
            size_t cpos = l.find("//");
            if (cpos != std::string::npos) l = l.substr(0, cpos);
            size_t eq = l.find('=');
            if (eq == std::string::npos) continue;
            std::string k = l.substr(0, eq);
            std::string v = l.substr(eq + 1);
            auto trim = [](std::string s) {
                size_t a = s.find_first_not_of(" \t");
                size_t z = s.find_last_not_of(" \t");
                return a == std::string::npos ? "" : s.substr(a, z - a + 1);
            };
            lines.emplace_back(trim(k), trim(v));
        }
    }

    auto get = [&](const std::string& key) -> const std::string* {
        for (const auto& l : lines)
            if (l.first == key) return &l.second;
        return nullptr;
    };

    std::vector<ChapterEntry> chapters;
    for (const auto& kv : lines) {
        const std::string& k = kv.first;
        const std::string& v = kv.second;
        bool first = k == "script";
        if (!first && k != "scriptAppend") continue;
        auto w = words(v);
        if (w.empty()) throw Error("Sushi2.ini: bad script line " + v);
        if (w.size() < 2) throw Error("Sushi2.ini: bad script line " + v);
        Part part;
        part.script = w[0];
        std::string call = w[1];
        if (!call.empty() && call[0] == '"') call = call.substr(1);
        if (call.find('(') == std::string::npos) call += "()";
        part.call = call;
        std::string name;
        for (size_t i = 2; i < w.size(); ++i) {
            const std::string& word = w[i];
            std::string val;
            if (!word.empty() && word[0] == '"') name = title(word.substr(1));
            else if (option(word, "Objects", val)) { part.hasObjects = true; part.objects = stem(val); }
            else if (option(word, "Lights", val)) { part.hasLights = true; part.lights = stem(val); }
            else if (word.size() >= 4 && word.rfind(".pth") == word.size() - 4) part.path = word;
            else {
                std::string dummy;
                if (!option(word, "POS", dummy)) throw Error("Sushi2.ini: bad script line " + v);
            }
        }
        if (!chapters.empty() && !first) chapters.back().parts.push_back(std::move(part));
        else { ChapterEntry c; c.title = name; c.parts.push_back(std::move(part)); chapters.push_back(std::move(c)); }
    }
    if (chapters.empty()) throw Error("Sushi2.ini names no scripts");

    std::vector<std::string> scenes;
    for (const auto& l : lines)
        if (l.first == "scene") scenes.push_back(stem(l.second));
    if (scenes.empty()) throw Error("Sushi2.ini names no scene");

    Settings s;
    s.scenes = scenes;
    s.quads = stem(get("screenQuads") ? *get("screenQuads") : "Quad.ati");
    s.near = number(lines, "near", 1.0f);
    s.far = number(lines, "far", 100000.0f);
    s.fov = number(lines, "fov", 50.0f);
    s.film = number(lines, "filmFormat", 35.0f);
    s.blur = number(lines, "maxDOFBlurRadius", 8.0f);
    s.fadeIn = number(lines, "fadeInTime", 0.0f);
    s.fadeOut = number(lines, "fadeOutTime", 0.0f);
    s.overlap = number(lines, "audioIntroOverlap", 0.0f);
    s.chapters = std::move(chapters);
    return s;
}

}  // namespace sushi
