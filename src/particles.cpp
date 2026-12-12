#include "particles.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cctype>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "reader.hpp"

namespace sushi::particles {

namespace {

constexpr float kStep = 1.0f / 60.0f;
constexpr float kTau = 6.283185307179586f;

std::vector<std::string> splitWords(const std::string& line) {
    std::vector<std::string> out;
    size_t at = 0;
    int part = 0;
    for (;;) {
        size_t quote = line.find('"', at);
        std::string piece = line.substr(at, quote == std::string::npos ? std::string::npos : quote - at);
        if (part % 2 == 0) {
            size_t a = 0;
            while (a < piece.size()) {
                while (a < piece.size() && std::isspace(uint8_t(piece[a]))) ++a;
                size_t b = a;
                while (b < piece.size() && !std::isspace(uint8_t(piece[b]))) ++b;
                if (b > a) out.push_back(piece.substr(a, b - a));
                a = b;
            }
        } else {
            out.push_back(piece);
        }
        if (quote == std::string::npos) break;
        at = quote + 1;
        ++part;
    }
    return out;
}

std::vector<Node> parseNodes(const std::string& text) {
    std::vector<std::vector<std::string>> lines;
    std::string cur;
    auto add = [&](const std::string& line) {
        std::vector<std::string> w = splitWords(line);
        if (!w.empty() && !(w[0].size() == 1 && w[0][0] == '\0')) lines.push_back(std::move(w));
    };
    for (char c : text) {
        if (c == '\n') { add(cur); cur.clear(); } else cur.push_back(c);
    }
    add(cur);

    size_t at = 0;
    std::function<std::vector<Node>()> block = [&]() -> std::vector<Node> {
        std::vector<Node> out;
        while (at < lines.size()) {
            const std::vector<std::string>& w = lines[at++];
            if (w[0].rfind("End", 0) == 0) return out;
            auto ahead = [&](const std::string& end) {
                for (size_t k = at; k < lines.size(); ++k) if (lines[k][0] == end) return true;
                return false;
            };
            bool opens = false;
            const std::string& head = w[0];
            if (head == "ParticleSystem" || head == "Emitter" || head == "Action" || head == "Transform" ||
                head == "Shape" || head == "KeyFrameChannel" || head == "ShaderParameters" || head == "EditableParam") {
                opens = head != "EditableParam" || (!w.empty() && w.back() == "KeyFrame");
            } else {
                opens = w.size() >= 2 && w[1] == "Param" && w.size() == 3 && ahead("EndParam");
            }
            Node n;
            n.words = w;
            if (opens) n.children = block();
            out.push_back(std::move(n));
        }
        return out;
    };
    return block();
}


glm::vec4 four(const std::vector<float>& v, size_t at = 0) {
    glm::vec4 out(0.0f);
    for (int k = 0; k < 4; ++k) if (at + size_t(k) < v.size()) out[k] = v[at + size_t(k)];
    return out;
}

struct Random {
    uint32_t state;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return float(state >> 8) / float(1 << 24);
    }
    float signedValue() { return next() * 2.0f - 1.0f; }
    glm::vec3 direction() {
        for (;;) {
            glm::vec3 v(signedValue(), signedValue(), signedValue());
            float l2 = glm::dot(v, v);
            if (l2 >= 1e-4f && l2 <= 1.0f) return v;
        }
    }
};

struct Param {
    enum Kind { Fixed, RandomValue, Curve, Keys } kind = Fixed;
    glm::vec4 fixed{0.0f};
    glm::vec4 middle{0.0f};
    glm::vec4 width{0.0f};
    size_t row = 0;
    float start = 0.0f;
    float end = 1.0f;
    bool add = false;
    std::vector<std::pair<float, float>> keys;

    static Param read(const Node& n) {
        Param p;
        const std::vector<float> v = n.numbers();
        std::string mode;
        for (const std::string& w : n.words)
            if (w == "Fixed" || w == "Random" || w == "KeyFrame") { mode = w; break; }
        if (mode == "Fixed") { p.kind = Fixed; p.fixed = four(v); return p; }
        if (mode == "Random") {
            p.kind = RandomValue;
            p.middle = four(v);
            if (v.size() >= 8) p.width = four(v, 4);
            return p;
        }
        if (mode == "KeyFrame") {
            if (const Node* c = n.child("KeyFrameChannel")) {
                p.kind = Keys;
                for (const Node& k : c->children) {
                    std::vector<float> kn = k.numbers();
                    if (kn.size() >= 2) p.keys.emplace_back(kn[0], kn[1]);
                }
                return p;
            }
            if (v.size() >= 3) {
                p.kind = Curve;
                p.row = size_t(std::max(0.0f, v[0]));
                p.start = v[1];
                p.end = v[2];
                for (const std::string& w : n.words) if (w == "Additive") p.add = true;
            }
        }
        return p;
    }

    glm::vec4 at(float time, const std::vector<std::vector<glm::vec4>>& curves, Random& random) const {
        switch (kind) {
            case Fixed: return fixed;
            case RandomValue:
                return glm::vec4(middle.x + (random.next() - 0.5f) * width.x,
                                middle.y + (random.next() - 0.5f) * width.y,
                                middle.z + (random.next() - 0.5f) * width.z,
                                middle.w + (random.next() - 0.5f) * width.w);
            case Curve: {
                if (row >= curves.size() || curves[row].empty()) return glm::vec4(0.0f);
                const auto& c = curves[row];
                float f = glm::clamp((time - start) / std::max(1e-6f, end - start), 0.0f, 1.0f) * float(c.size() - 1);
                size_t i = std::min<size_t>(size_t(f), c.size() - 1);
                float frac = f - std::floor(f);
                const glm::vec4& a = c[i];
                const glm::vec4& b = c[std::min(i + 1, c.size() - 1)];
                return a * (1.0f - frac) + b * frac;
            }
            case Keys: {
                if (keys.empty()) return glm::vec4(0.0f);
                size_t i = 0;
                for (size_t k = 0; k < keys.size(); ++k) if (keys[k].first <= time) i = k; else break;
                float v = keys[i].second;
                if (i + 1 < keys.size() && keys[i + 1].first > keys[i].first)
                    v += (keys[i + 1].second - keys[i].second) *
                         glm::clamp((time - keys[i].first) / (keys[i + 1].first - keys[i].first), 0.0f, 1.0f);
                return glm::vec4(v);
            }
        }
        return glm::vec4(0.0f);
    }

    float life() const {
        if (kind == Fixed || kind == RandomValue) return fixed.x > 0.0f ? fixed.x : middle.x;
        return 5.0f;
    }
};

struct Transform {
    glm::mat4 local{1.0f};
    std::shared_ptr<Clip> clip;
    float offset = 0.0f;

    static Transform read(const Node& n, const ClipLookup& lookup) {
        Transform t;
        auto vec = [&](const char* name, glm::vec3 or_) {
            const Node* c = n.child(name);
            if (!c) return or_;
            std::vector<float> v = c->numbers();
            if (v.size() < 3) return or_;
            return glm::vec3(v[0], v[1], v[2]);
        };
        glm::vec3 r = vec("Rotation", glm::vec3(0.0f));
        glm::quat q = glm::angleAxis(glm::radians(r.z), glm::vec3(0, 0, 1)) *
                      glm::angleAxis(glm::radians(r.y), glm::vec3(0, 1, 0)) *
                      glm::angleAxis(glm::radians(r.x), glm::vec3(1, 0, 0));
        t.local = glm::translate(glm::mat4(1.0f), vec("Translation", glm::vec3(0.0f))) *
                  glm::mat4_cast(q) * glm::scale(glm::mat4(1.0f), vec("Scale", glm::vec3(1.0f)));
        if (const Node* a = n.child("Animation")) {
            for (const std::string& w : a->words) {
                std::string l = w;
                for (char& c : l) c = char(std::tolower(uint8_t(c)));
                if (l.size() >= 4 && l.compare(l.size() - 4, 4, ".sa2") == 0) {
                    t.clip = lookup(w);
                    std::vector<float> nums = a->numbers();
                    t.offset = nums.empty() ? 0.0f : nums.back();
                    break;
                }
            }
        }
        return t;
    }
    glm::mat4 at(float time) const {
        if (!clip) return local;
        glm::mat4 m(1.0f);
        Place p = clip->bone(0, std::max(0.0f, time) + offset);
        std::memcpy(&m[0][0], p.matrix, 16 * sizeof(float));
        return m * local;
    }
};

struct Shape {
    enum Kind { Ellipsoid, Box, Cylinder, Torus, Plane } kind = Ellipsoid;
    glm::vec3 center{0.0f};
    glm::vec3 dim{0.0f};
    glm::vec3 axis{0.0f, 1.0f, 0.0f};
    float length = 0.0f;
    float radius = 0.0f;
    float torus[3]{0.0f, 0.0f, 0.0f};

    static Shape read(const Node& n) {
        Shape s;
        if (n.words.size() < 2) return s;
        auto vec = [&](const char* name, glm::vec3 or_) {
            const Node* c = n.child(name);
            if (!c) return or_;
            std::vector<float> v = c->numbers();
            if (v.size() < 3) return or_;
            return glm::vec3(v[0], v[1], v[2]);
        };
        s.center = vec("Center", glm::vec3(0.0f));
        const std::string& type = n.words[1];
        if (type == "Ellipsoid") { s.kind = Ellipsoid; s.dim = vec("Dim", glm::vec3(0.0f)) * 0.5f; }
        else if (type == "Box") { s.kind = Box; s.dim = vec("Dim", glm::vec3(0.0f)) * 0.5f; }
        else if (type == "Cylinder") {
            s.kind = Cylinder; s.axis = vec("Axis", glm::vec3(0, 1, 0));
            s.length = n.number("Length", 0.0f); s.radius = n.number("Radius", 0.0f);
        } else if (type == "Torus") {
            s.kind = Torus;
            s.torus[0] = n.number("Radius1", 0.0f); s.torus[1] = n.number("Radius2", 0.0f); s.torus[2] = n.number("Radius3", 0.0f);
        } else { s.kind = Plane; s.axis = vec("Normal", glm::vec3(0, 1, 0)); }
        return s;
    }

    glm::vec3 point(Random& r) const {
        switch (kind) {
            case Ellipsoid: return center + r.direction() * dim;
            case Box: return center + glm::vec3(r.signedValue(), r.signedValue(), r.signedValue()) * dim;
            case Cylinder: {
                glm::vec3 ax = glm::length(axis) > 1e-6f ? glm::normalize(axis) : glm::vec3(0, 1, 0);
                glm::vec3 helper = std::fabs(ax.y) < 0.9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
                glm::vec3 x = glm::normalize(glm::cross(helper, ax));
                glm::vec3 y = glm::cross(ax, x);
                float a = r.next() * kTau, s = std::sqrt(r.next()) * radius;
                return center + (x * std::cos(a) + y * std::sin(a)) * s + ax * (r.signedValue() * 0.5f * length);
            }
            case Torus: {
                float a = r.next() * kTau, b = r.next() * kTau, s = std::sqrt(r.next()) * torus[1];
                glm::vec3 out(std::cos(a), 0.0f, std::sin(a));
                return center + out * (torus[0] + s * std::cos(b)) + glm::vec3(0, 1, 0) * (s * std::sin(b));
            }
            case Plane: return center;
        }
        return center;
    }
};

struct Emitter {
    Param rate, velocity, rotation, color, life, size, texFrame;
    glm::vec4 inherit{0.0f};
    Transform transform;
    Shape shape;
};

struct Action {
    enum Kind { Attributes, Accelerate, Damp, Wander, Kill, Advect } kind = Attributes;
    std::vector<std::pair<std::string, Param>> attributes;
    Param param;
    float coefficient = 0.0f;
    float threshold = 0.0f;
    Transform transform;
    Shape shape;
};

}  // namespace

// ---------------- Node helpers ----------------

const Node* Node::child(const std::string& name) const {
    for (const Node& c : children) if (!c.words.empty() && c.words[0] == name) return &c;
    return nullptr;
}
std::vector<const Node*> Node::all(const std::string& name) const {
    std::vector<const Node*> out;
    for (const Node& c : children) if (!c.words.empty() && c.words[0] == name) out.push_back(&c);
    return out;
}
std::vector<float> Node::numbers() const {
    std::vector<float> out;
    for (const std::string& w : words) {
        try { size_t used = 0; float v = std::stof(w, &used); if (used == w.size()) out.push_back(v); }
        catch (...) {}
    }
    return out;
}
float Node::number(const std::string& name, float or_) const {
    const Node* c = child(name);
    if (!c) return or_;
    std::vector<float> n = c->numbers();
    return n.empty() ? or_ : n[0];
}
bool Node::is(const std::string& name) const {
    const Node* c = child(name);
    return c && c->words.size() > 1 && c->words[1] == "TRUE";
}

// ---------------- file reader ----------------

std::vector<Source> readParticles(const std::vector<uint8_t>& data) {
    Reader r(data);
    r.magic(0x17, "SushiParticles01.03.00");
    size_t n = r.count();
    const uint8_t* textBytes = r.bytes(n);
    std::string text(reinterpret_cast<const char*>(textBytes), n);
    std::vector<Node> root = parseNodes(text);
    std::vector<Source> systems;
    systems.reserve(root.size());
    for (Node& node : root) {
        Source s;
        s.text = std::move(node);
        s.header = readShaderHeader(r);
        systems.push_back(std::move(s));
    }
    for (Source& s : systems) {
        for (size_t k = 0; k < s.header.textures.size(); ++k) {
            const uint8_t* raw = r.bytes(kTextureRecordSize);
            SushiTexture t;
            t.raw.assign(raw, raw + kTextureRecordSize);
            t.name = Reader::cstr(raw, 0x100);
            uint32_t count = Reader::u32_at(raw, 0x1c4);
            t.texels = r.vec(count);
            s.textures.push_back(std::move(t));
        }
    }
    for (Source& s : systems) {
        const Node* sizeNode = s.text.child("KeyFrameTexSize");
        std::vector<float> size = sizeNode ? sizeNode->numbers() : std::vector<float>();
        if (size.size() < 2) r.fail("no KeyFrameTexSize");
        size_t w = size_t(size[0]), h = size_t(size[1]);
        for (size_t row = 0; row < h; ++row) {
            std::vector<float> nums = r.f32s(w * 4);
            std::vector<glm::vec4> steps;
            steps.reserve(w);
            for (size_t i = 0; i < w; ++i)
                steps.emplace_back(nums[i * 4], nums[i * 4 + 1], nums[i * 4 + 2], nums[i * 4 + 3]);
            s.curves.push_back(std::move(steps));
        }
    }
    return systems;
}

ShaderKind shaderKindForName(const std::string& shaderName) {
    std::string n = shaderName;
    for (char& c : n) c = char(std::tolower(uint8_t(c)));
    if (n.find("pbbverticalsplashlit_") != std::string::npos)
        return n.find("_additive.ssh") != std::string::npos ? ShaderKind::SplashAdditive : ShaderKind::Splash;
    if (n.find("pbbdroplets") != std::string::npos) return ShaderKind::Droplets;
    return ShaderKind::Billboard;
}

// ---------------- simulation ----------------

struct System::Impl {
    float start = 0.0f, end = 1e30f;
    bool enabled = false, sort = false;
    glm::vec2 tile{1.0f, 1.0f};
    size_t most = 100;
    float warmUp = 0.0f;
    std::vector<Emitter> emitters;
    std::vector<Action> actions;
    std::vector<std::vector<glm::vec4>> curves;
    std::vector<std::pair<std::string, Param>> moving;
    uint32_t seed = 1;
    Random random{1};
    std::vector<float> owed;
    std::vector<Particle> particles;
    uint32_t made = 0;
    long long steps = 0;
    bool ready = false;
    std::vector<std::pair<std::string, float>> params;

    void step(float time) {
        Random& r = random;
        for (Particle& p : particles) p.age += kStep;
        particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return !(p.age < p.life); }), particles.end());

        for (size_t ei = 0; ei < emitters.size(); ++ei) {
            Emitter& e = emitters[ei];
            owed[ei] += std::max(0.0f, e.rate.at(time, curves, r).x) * kStep;
            glm::mat4 now = e.transform.at(time);
            glm::mat4 before = e.transform.at(time - kStep);
            while (owed[ei] >= 1.0f) {
                owed[ei] -= 1.0f;
                if (particles.size() >= most) continue;
                float f = r.next();
                glm::vec3 inside = e.shape.point(r);
                glm::vec3 pNow = glm::vec3(now * glm::vec4(inside, 1.0f));
                glm::vec3 pBefore = glm::vec3(before * glm::vec4(inside, 1.0f));
                glm::vec3 position = glm::mix(pNow, pBefore, f);
                glm::vec4 v = e.velocity.at(time, curves, r);
                glm::vec3 velocity = glm::vec3(now * glm::vec4(v.x, v.y, v.z, 0.0f));
                glm::vec3 own = (glm::vec3(now[3]) - glm::vec3(before[3])) / kStep;
                velocity += own * glm::vec3(e.inherit);
                float texFrame = e.texFrame.at(time, curves, r).x;
                Particle p;
                p.position = position;
                p.velocity = velocity;
                p.age = f * kStep;
                p.life = e.life.at(time, curves, r).x;
                p.color = e.color.at(time, curves, r);
                p.size = e.size.at(time, curves, r).x;
                p.texFrame = texFrame;
                p.firstFrame = texFrame;
                p.rotation = e.rotation.at(time, curves, r);
                p.id = ++made;
                particles.push_back(p);
            }
        }

        for (const Action& a : actions) {
            switch (a.kind) {
                case Action::Attributes:
                    for (Particle& p : particles) {
                        for (const auto& [name, param] : a.attributes) {
                            glm::vec4 v = param.at(p.age, curves, r);
                            bool add = param.kind == Param::Curve && param.add;
                            if (name == "Color") p.color = v;
                            else if (name == "Size") p.size = v.x;
                            else if (name == "TexFrame") p.texFrame = v.x + (add ? p.firstFrame : 0.0f);
                        }
                    }
                    break;
                case Action::Accelerate: {
                    glm::vec4 v = a.param.at(time, curves, r);
                    glm::vec3 dv(v.x, v.y, v.z);
                    for (Particle& p : particles) p.velocity += dv * kStep;
                    break;
                }
                case Action::Damp:
                    for (Particle& p : particles)
                        if (glm::length(p.velocity) > a.threshold) p.velocity *= std::max(0.0f, 1.0f - a.coefficient * kStep);
                    break;
                case Action::Wander:
                    for (Particle& p : particles) p.velocity += r.direction() * (a.param.at(time, curves, r).x * kStep);
                    break;
                case Action::Kill: {
                    if (a.shape.kind != Shape::Plane) break;
                    glm::mat4 m = a.transform.at(time);
                    glm::vec3 c = glm::vec3(m * glm::vec4(a.shape.center, 1.0f));
                    glm::vec3 n = glm::mat3(m) * a.shape.axis;
                    particles.erase(std::remove_if(particles.begin(), particles.end(), [&](const Particle& p) { return glm::dot(p.position - c, n) < 0.0f; }), particles.end());
                    break;
                }
                case Action::Advect: {
                    glm::mat4 m = a.transform.at(time) * glm::inverse(a.transform.at(time - kStep));
                    for (Particle& p : particles) p.position = glm::vec3(m * glm::vec4(p.position, 1.0f));
                    break;
                }
            }
        }
        for (Particle& p : particles) p.position += p.velocity * kStep;
    }
};

System::System(const Source& source, float start, float end, uint32_t seed, const ClipLookup& clipLookup)
    : impl_(std::make_unique<Impl>()) {
    Impl& s = *impl_;
    s.start = start;
    s.end = end;
    s.enabled = source.text.is("Enabled");
    s.sort = source.text.is("Sort");
    s.curves = source.curves;
    s.seed = seed;
    s.random.state = seed;
    const Node* tileNode = source.text.child("TextureTile");
    std::vector<float> tile = tileNode ? tileNode->numbers() : std::vector<float>();
    if (tile.size() >= 2) s.tile = glm::vec2(tile[0], tile[1]);
    s.most = size_t(std::max(0.0f, source.text.number("MaxParticles", 100.0f)));
    s.warmUp = source.text.number("WarmUp", 0.0f);

    for (const Node* e : source.text.all("Emitter")) {
        if (!e->is("Enabled")) continue;
        auto param = [&](const char* name, Param or_) {
            const Node* c = e->child(name);
            return c ? Param::read(*c) : or_;
        };
        Emitter em;
        em.rate = param("EmissionRate", Param{});
        em.inherit = glm::vec4(0.0f);
        if (const Node* n = e->child("AddEmitterVelocity")) {
            if (n->words.size() > 1 && n->words[1] == "TRUE") em.inherit = glm::vec4(1.0f);
            else em.inherit = four(n->numbers());
        }
        if (const Node* t = e->child("Transform")) em.transform = Transform::read(*t, clipLookup);
        if (const Node* sh = e->child("Shape")) em.shape = Shape::read(*sh);
        em.velocity = param("Velocity", Param{});
        em.rotation = param("Rotation", Param{});
        em.color = param("Color", Param{});
        if (!e->child("Color")) em.color.fixed = glm::vec4(1.0f);
        em.life = param("Lifetime", Param{});
        if (!e->child("Lifetime")) em.life.fixed = glm::vec4(1.0f);
        em.size = param("Size", Param{});
        if (!e->child("Size")) em.size.fixed = glm::vec4(1.0f);
        em.texFrame = param("TexFrame", Param{});
        s.emitters.push_back(std::move(em));
    }
    s.owed.assign(s.emitters.size(), 0.0f);

    for (const Node* a : source.text.all("Action")) {
        if (!a->is("Enabled")) continue;
        auto param = [&](const char* name) -> Param {
            const Node* c = a->child(name);
            return c ? Param::read(*c) : Param{};
        };
        auto transform = [&]() -> Transform {
            const Node* t = a->child("Transform");
            return t ? Transform::read(*t, clipLookup) : Transform{};
        };
        std::string type = a->words.size() > 1 ? a->words[1] : "";
        if (type == "AttribAnim") {
            Action act; act.kind = Action::Attributes;
            for (const char* name : {"Color", "Size", "TexFrame", "Rotation"}) {
                const Node* c = a->child(name);
                if (c) act.attributes.emplace_back(name, Param::read(*c));
            }
            s.actions.push_back(std::move(act));
        } else if (type == "ConstAccel") {
            Action act; act.kind = Action::Accelerate; act.param = param("Accel"); s.actions.push_back(std::move(act));
        } else if (type == "Damping") {
            Action act; act.kind = Action::Damp; act.coefficient = a->number("Coefficient", 0.0f); act.threshold = a->number("Threshold", 0.0f); s.actions.push_back(std::move(act));
        } else if (type == "Wander") {
            Action act; act.kind = Action::Wander; act.param = param("Magnitude"); s.actions.push_back(std::move(act));
        } else if (type == "Kill") {
            const Node* shape = a->child("Shape");
            if (!shape) continue;
            Action act; act.kind = Action::Kill; act.transform = transform(); act.shape = Shape::read(*shape); s.actions.push_back(std::move(act));
        } else if (type == "ObjectBasedAdvect") {
            Action act; act.kind = Action::Advect; act.transform = transform(); s.actions.push_back(std::move(act));
        }
    }

    for (const Node* p : source.text.all("ShaderParameters"))
        for (const Node* e : p->all("EditableParam")) {
            if (e->words.size() < 2) continue;
            s.moving.emplace_back(e->words[1], Param::read(*e));
        }
}

System::~System() = default;

bool System::go(float time) {
    Impl& s = *impl_;
    if (!s.enabled || time < s.start || time >= s.end) { s.ready = false; return false; }
    long long want = (long long)((time - s.start) / kStep);
    if (!s.ready || want < s.steps || want > s.steps + 240) {
        long long before = (long long)(s.warmUp / kStep);
        float longest = 1.0f;
        for (const Emitter& e : s.emitters) longest = std::max(longest, e.life.life());
        long long lifeSteps = (long long)(longest * 1.5f / kStep);
        s.particles.clear();
        s.random.state = s.seed;
        std::fill(s.owed.begin(), s.owed.end(), 0.0f);
        s.made = 0;
        s.steps = std::max(-before, want - lifeSteps);
        s.ready = true;
    }
    while (s.steps < want) {
        ++s.steps;
        s.step(float(s.steps) * kStep);
    }
    float at = time - s.start;
    s.params.clear();
    for (auto& [name, p] : s.moving)
        s.params.emplace_back(name, p.at(at, s.curves, s.random).x);

    enabled = s.enabled;
    sort = s.sort;
    tile = s.tile;
    particles = s.particles;
    params = s.params;
    return true;
}

}  // namespace sushi::particles
