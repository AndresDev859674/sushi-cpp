#include "texture.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace sushi {

// ---------- Sushi record ----------

TexFormat SushiTexture::format() const {
    if (raw.size() < 0x104) return TexFormat::Unknown;
    switch (Reader::u32_at(raw.data(), 0x100)) {
        case 0: return TexFormat::L8;
        case 3: return TexFormat::Argb8;
        case 4: return TexFormat::Xrgb8;
        case 6: return TexFormat::Dxt1;
        case 8: return TexFormat::Dxt5;
        case 11: return TexFormat::Abgr16;
        case 12: return TexFormat::V16u16;
        case 14: return TexFormat::A2r10g10b10;
        case 15: return TexFormat::S8888;
        case 16: return TexFormat::Ati2n;
        case 19: return TexFormat::Ati1n;
        default: return TexFormat::Unknown;
    }
}

uint32_t SushiTexture::width() const {
    if (raw.size() < 0x1d4) return 0;
    return uint32_t(raw[0x1d0]) | (uint32_t(raw[0x1d1]) << 8);
}
uint32_t SushiTexture::height() const {
    if (raw.size() < 0x1d4) return 0;
    return uint32_t(raw[0x1d2]) | (uint32_t(raw[0x1d3]) << 8);
}
uint32_t SushiTexture::faces() const { return raw.size() > 0x1d4 ? raw[0x1d4] : 1; }
bool SushiTexture::isCube() const { return raw.size() > 0x1d5 && raw[0x1d5] == 1; }
uint32_t SushiTexture::faceSize() const { return raw.size() >= 0x1c4 ? Reader::u32_at(raw.data(), 0x1c0) : 0; }
uint32_t SushiTexture::texelCount() const { return raw.size() >= 0x1c8 ? Reader::u32_at(raw.data(), 0x1c4) : 0; }

SushiTexture readSushiTexture(Reader& r, const uint8_t* raw /*0x1ed*/) {
    SushiTexture t;
    t.raw.assign(raw, raw + kTextureRecordSize);
    t.name = Reader::cstr(raw, 0x100);  // name at +0
    uint32_t n = Reader::u32_at(raw, 0x1c4);
    t.texels = r.vec(n);
    return t;
}

// ---------- level sizes ----------

size_t levelSize(TexFormat fmt, uint32_t w, uint32_t h) {
    size_t blocks = (size_t(w + 3) / 4) * (size_t(h + 3) / 4);
    switch (fmt) {
        case TexFormat::L8: return size_t(w) * h;
        case TexFormat::Abgr16: return size_t(w) * h * 8;
        case TexFormat::Argb8:
        case TexFormat::Xrgb8:
        case TexFormat::V16u16:
        case TexFormat::A2r10g10b10:
        case TexFormat::S8888: return size_t(w) * h * 4;
        case TexFormat::Dxt1:
        case TexFormat::Ati1n: return blocks * 8;
        case TexFormat::Dxt3:
        case TexFormat::Dxt5:
        case TexFormat::Ati2n: return blocks * 16;
        default: return 0;
    }
}

size_t levelSizeDXT(uint32_t w, uint32_t h, size_t bytesPerBlock) {
    return (size_t(w + 3) / 4) * (size_t(h + 3) / 4) * bytesPerBlock;
}

// ---------- DXT decode ----------

static void expand565(uint16_t v, int rgb[3]) {
    rgb[0] = int((v >> 11) & 31) * 255 / 31;
    rgb[1] = int((v >> 5) & 63) * 255 / 63;
    rgb[2] = int(v & 31) * 255 / 31;
}

uint8_t rampChannel(const uint8_t* b, size_t i) {
    uint32_t a0 = b[0], a1 = b[1];
    uint8_t ab[8] = {0};
    std::memcpy(ab, b + 2, 6);
    uint64_t codes;
    std::memcpy(&codes, ab, 8);  // little-endian 48-bit
    uint32_t code = uint32_t((codes >> (3 * i)) & 7);
    bool up = a0 > a1;
    uint32_t out;
    if (code == 0) out = a0;
    else if (code == 1) out = a1;
    else if (up) out = ((8 - code) * a0 + (code - 1) * a1) / 7;
    else if (code == 6) out = 0;
    else if (code == 7) out = 255;
    else out = ((6 - code) * a0 + (code - 1) * a1) / 5;
    return uint8_t(out);
}

static void dxtColorBlock(const uint8_t* color, bool dxt1, bool alphaPunch, uint8_t px[16][4], bool fourForced) {
    uint16_t c0 = uint16_t(color[0] | (uint16_t(color[1]) << 8));
    uint16_t c1 = uint16_t(color[2] | (uint16_t(color[3]) << 8));
    int rgb0[3], rgb1[3];
    expand565(c0, rgb0);
    expand565(c1, rgb1);
    int pal[4][3];
    pal[0][0] = rgb0[0]; pal[0][1] = rgb0[1]; pal[0][2] = rgb0[2];
    pal[1][0] = rgb1[0]; pal[1][1] = rgb1[1]; pal[1][2] = rgb1[2];
    bool four = fourForced || c0 > c1;
    if (four) {
        for (int i = 0; i < 3; ++i) {
            pal[2][i] = (2 * pal[0][i] + pal[1][i]) / 3;
            pal[3][i] = (pal[0][i] + 2 * pal[1][i]) / 3;
        }
    } else {
        for (int i = 0; i < 3; ++i) {
            pal[2][i] = (pal[0][i] + pal[1][i]) / 2;
            pal[3][i] = 0;
        }
    }
    uint32_t bits;
    std::memcpy(&bits, color + 4, 4);
    for (int i = 0; i < 16; ++i) {
        int k = int((bits >> (2 * i)) & 3);
        px[i][0] = uint8_t(pal[k][0]);
        px[i][1] = uint8_t(pal[k][1]);
        px[i][2] = uint8_t(pal[k][2]);
        bool transparent = dxt1 && !four && k == 3;
        px[i][3] = transparent ? 0 : 255;
        (void)alphaPunch;
    }
}

static void pasteBlock(uint8_t* out, uint32_t w, uint32_t h, size_t blockIndex, const uint8_t px[16][4]) {
    size_t blocksPerRow = (w + 3) / 4;
    size_t bx = (blockIndex % blocksPerRow) * 4;
    size_t by = (blockIndex / blocksPerRow) * 4;
    for (int j = 0; j < 16; ++j) {
        size_t x = bx + j % 4, y = by + j / 4;
        if (x < w && y < h) std::memcpy(out + (y * w + x) * 4, px[j], 4);
    }
}

void decodeDxt1(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba) {
    std::memset(outRgba, 0, size_t(w) * h * 4);
    size_t blocksPerRow = (w + 3) / 4;
    size_t nblocks = blocksPerRow * ((h + 3) / 4);
    for (size_t i = 0; i < nblocks; ++i) {
        uint8_t px[16][4];
        dxtColorBlock(data + i * 8, true, true, px, false);
        pasteBlock(outRgba, w, h, i, px);
    }
}

void decodeDxt3(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba) {
    std::memset(outRgba, 0, size_t(w) * h * 4);
    size_t blocksPerRow = (w + 3) / 4;
    size_t nblocks = blocksPerRow * ((h + 3) / 4);
    for (size_t i = 0; i < nblocks; ++i) {
        const uint8_t* block = data + i * 16;
        uint8_t px[16][4];
        dxtColorBlock(block + 8, false, false, px, true);
        for (int j = 0; j < 16; ++j) {
            int nibble = (block[j / 2] >> (4 * (j % 2))) & 0xf;
            px[j][3] = uint8_t(nibble * 17);
        }
        pasteBlock(outRgba, w, h, i, px);
    }
}

void decodeDxt5(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba) {
    std::memset(outRgba, 0, size_t(w) * h * 4);
    size_t blocksPerRow = (w + 3) / 4;
    size_t nblocks = blocksPerRow * ((h + 3) / 4);
    for (size_t i = 0; i < nblocks; ++i) {
        const uint8_t* block = data + i * 16;
        uint8_t px[16][4];
        dxtColorBlock(block + 8, false, false, px, true);
        for (int j = 0; j < 16; ++j) px[j][3] = rampChannel(block, size_t(j));
        pasteBlock(outRgba, w, h, i, px);
    }
}

void decodeAti1n(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba) {
    std::memset(outRgba, 0, size_t(w) * h * 4);
    size_t blocksPerRow = (w + 3) / 4;
    size_t nblocks = blocksPerRow * ((h + 3) / 4);
    for (size_t i = 0; i < nblocks; ++i) {
        uint8_t px[16][4];
        for (int j = 0; j < 16; ++j) {
            px[j][0] = rampChannel(data + i * 8, size_t(j));
            px[j][1] = 0; px[j][2] = 0; px[j][3] = 255;
        }
        pasteBlock(outRgba, w, h, i, px);
    }
}

void decodeAti2n(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba) {
    std::memset(outRgba, 0, size_t(w) * h * 4);
    size_t blocksPerRow = (w + 3) / 4;
    size_t nblocks = blocksPerRow * ((h + 3) / 4);
    for (size_t i = 0; i < nblocks; ++i) {
        const uint8_t* block = data + i * 16;
        uint8_t px[16][4];
        for (int j = 0; j < 16; ++j) {
            px[j][0] = rampChannel(block + 8, size_t(j));
            px[j][1] = rampChannel(block, size_t(j));
            px[j][2] = 0; px[j][3] = 255;
        }
        pasteBlock(outRgba, w, h, i, px);
    }
}

// ---------- Sushi decode ----------

static float halfToFloat(uint16_t h) {
    uint32_t sign = (h & 0x8000u) << 16;
    uint32_t exp = (h >> 10) & 0x1f;
    uint32_t mant = h & 0x3ff;
    uint32_t bits;
    if (exp == 0) {
        if (mant == 0) { bits = sign; }
        else {
            exp = 127 - 15 + 1;
            while (!(mant & 0x400)) { mant <<= 1; exp--; }
            mant &= ~0x400u;
            bits = sign | (exp << 23) | (mant << 13);
        }
    } else if (exp == 31) bits = sign | 0x7f800000u | (mant << 13);
    else bits = sign | ((exp - 15 + 127) << 23) | (mant << 13);
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}

static uint8_t clamp255(int v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); }
static uint8_t floatToByte(float v) { return clamp255(int(std::lround(v * 255.0f))); }

static std::vector<uint8_t> decodeLevel(TexFormat fmt, uint32_t w, uint32_t h, const uint8_t* data) {
    std::vector<uint8_t> out;
    switch (fmt) {
        case TexFormat::L8: {
            out.resize(size_t(w) * h * 4);
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                uint8_t l = data[i];
                out[i * 4] = l; out[i * 4 + 1] = l; out[i * 4 + 2] = l; out[i * 4 + 3] = 255;
            }
            break;
        }
        case TexFormat::Argb8: {
            size_t n = size_t(w) * h;
            out.resize(n * 4);
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* p = data + i * 4;
                out[i * 4] = p[2]; out[i * 4 + 1] = p[1]; out[i * 4 + 2] = p[0]; out[i * 4 + 3] = p[3];
            }
            break;
        }
        case TexFormat::Xrgb8: {
            size_t n = size_t(w) * h;
            out.resize(n * 4);
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* p = data + i * 4;
                out[i * 4] = p[2]; out[i * 4 + 1] = p[1]; out[i * 4 + 2] = p[0]; out[i * 4 + 3] = 255;
            }
            break;
        }
        case TexFormat::Abgr16: {  // four 16-bit halves -> RGBA8 (decoded from half, re-quantized)
            size_t n = size_t(w) * h * 4;
            out.resize(size_t(w) * h * 4);
            for (size_t i = 0; i < n; ++i) {
                uint16_t v = uint16_t(data[i * 2] | (uint16_t(data[i * 2 + 1]) << 8));
                // sushi decodes half(v/65535); here convert half directly
                float f = halfToFloat(v);
                out[i] = floatToByte(f);
            }
            break;
        }
        case TexFormat::V16u16: {
            size_t n = size_t(w) * h * 2;
            out.resize(size_t(w) * h * 4);
            size_t o = 0;
            for (size_t i = 0; i < size_t(w) * h; ++i) {
                for (int k = 0; k < 2; ++k) {
                    int16_t v;
                    std::memcpy(&v, data + (i * 2 + k) * 2, 2);
                    float f = v / 32767.0f; if (f < -1.0f) f = -1.0f;
                    out[o++] = floatToByte((f + 1.0f) * 0.5f);  // pack snorm into unsigned for GL
                }
                out[o++] = 255; out[o++] = 255;
            }
            (void)n;
            break;
        }
        case TexFormat::A2r10g10b10: {
            size_t n = size_t(w) * h;
            out.resize(n * 4);
            for (size_t i = 0; i < n; ++i) {
                uint32_t v = Reader::u32_at(data, i * 4);
                uint32_t r = v & 0x3ff, g = (v >> 10) & 0x3ff, b = (v >> 20) & 0x3ff, a = (v >> 30) & 3;
                out[i * 4] = uint8_t(r * 255 / 1023);
                out[i * 4 + 1] = uint8_t(g * 255 / 1023);
                out[i * 4 + 2] = uint8_t(b * 255 / 1023);
                out[i * 4 + 3] = uint8_t(a * 85);
            }
            break;
        }
        case TexFormat::S8888: {
            size_t n = size_t(w) * h * 4;
            out.resize(n);
            for (size_t i = 0; i < n; ++i) {
                int s = int(int8_t(data[i]));
                out[i] = uint8_t(s + 127);  // map snorm -> unorm approx
            }
            break;
        }
        case TexFormat::Dxt1: out.resize(size_t(w) * h * 4); decodeDxt1(data, w, h, out.data()); break;
        case TexFormat::Dxt3: out.resize(size_t(w) * h * 4); decodeDxt3(data, w, h, out.data()); break;
        case TexFormat::Dxt5: out.resize(size_t(w) * h * 4); decodeDxt5(data, w, h, out.data()); break;
        case TexFormat::Ati1n: out.resize(size_t(w) * h * 4); decodeAti1n(data, w, h, out.data()); break;
        case TexFormat::Ati2n: out.resize(size_t(w) * h * 4); decodeAti2n(data, w, h, out.data()); break;
        default: break;
    }
    return out;
}

std::vector<std::vector<Level>> splitLevels(const SushiTexture& t, bool keepCompressed) {
    std::vector<std::vector<Level>> facesOut;
    TexFormat fmt = t.format();
    uint32_t faces = t.faces();
    if (faces == 0) return facesOut;
    if (t.texels.empty()) return facesOut;
    if (fmt == TexFormat::Unknown) return facesOut;
    size_t perFace = t.texels.size() / faces;
    size_t lsize0 = levelSize(fmt, t.width(), t.height());
    (void)lsize0;

    bool compressed = keepCompressed && (fmt == TexFormat::Dxt1 || fmt == TexFormat::Dxt5 || fmt == TexFormat::Dxt3);
    // GL format ids (filled by renderer); left 0 here.
    for (uint32_t face = 0; face < faces; ++face) {
        const uint8_t* faceData = t.texels.data() + size_t(face) * perFace;
        size_t faceSize = perFace;
        std::vector<Level> mips;
        uint32_t w = t.width(), h = t.height();
        size_t pos = 0;
        while (pos < faceSize) {
            size_t n = levelSize(fmt, w, h);
            if (n == 0 || pos + n > faceSize) break;
            Level lvl;
            lvl.width = w; lvl.height = h;
            const uint8_t* src = faceData + pos;
            if (compressed && (w % 4 == 0) && (h % 4 == 0)) {
                lvl.compressed = true;
                lvl.blocks.assign(src, src + n);
            } else {
                lvl.rgba = decodeLevel(fmt, w, h, src);
            }
            mips.push_back(std::move(lvl));
            pos += n;
            if (w == 1 && h == 1) break;
            w = std::max(1u, w / 2); h = std::max(1u, h / 2);
        }
        facesOut.push_back(std::move(mips));
    }
    return facesOut;
}

std::vector<std::vector<Level>> decode(const SushiTexture& t) { return splitLevels(t, false); }

// ---------- misc ----------

void flipVertical(Level& l) {
    if (l.rgba.empty() || l.width == 0 || l.height == 0) return;
    size_t row = size_t(l.width) * 4;
    std::vector<uint8_t> tmp(row);
    for (uint32_t y = 0; y < l.height / 2; ++y) {
        uint8_t* a = l.rgba.data() + size_t(y) * row;
        uint8_t* b = l.rgba.data() + size_t(l.height - 1 - y) * row;
        std::memcpy(tmp.data(), a, row);
        std::memcpy(a, b, row);
        std::memcpy(b, tmp.data(), row);
    }
}

void bgraToRgba(uint8_t* p, size_t pixels) {
    for (size_t i = 0; i < pixels; ++i) std::swap(p[i * 4], p[i * 4 + 2]);
}

// ---------- TGA ----------

bool readTga(const std::vector<uint8_t>& data, Level& out) {
    if (data.size() < 18) return false;
    uint8_t idLen = data[0];
    uint8_t colorMapType = data[1];
    uint8_t type = data[2];
    uint16_t cmapFirst = uint16_t(data[3] | (uint16_t(data[4]) << 8));
    uint16_t cmapLen = uint16_t(data[5] | (uint16_t(data[6]) << 8));
    uint8_t cmapDepth = data[7];
    uint16_t width = uint16_t(data[12] | (uint16_t(data[13]) << 8));
    uint16_t height = uint16_t(data[14] | (uint16_t(data[15]) << 8));
    uint8_t bpp = data[16];
    uint8_t desc = data[17];
    if (width == 0 || height == 0) return false;
    if (colorMapType == 1 && (type == 1 || type == 9)) {
        // color-mapped; implement minimal 24/32-bit palette
    }
    bool rle = type == 9 || type == 10 || type == 11;
    bool colorMapped = type == 1 || type == 9;
    bool gray = type == 3 || type == 11;
    bool color = type == 2 || type == 10;
    if (!(color || gray || colorMapped)) return false;
    size_t pos = 18 + idLen;
    // skip palette
    if (colorMapped) {
        size_t palBytes = size_t(cmapLen) * (cmapDepth + 7) / 8;
        pos += palBytes;
    }
    size_t pixels = size_t(width) * height;
    std::vector<uint8_t> rgba(pixels * 4);
    int bytesPer = bpp / 8;
    if (gray) bytesPer = 1;
    if (bytesPer != 1 && bytesPer != 3 && bytesPer != 4 && !colorMapped) return false;

    auto putPixel = [&](size_t idx, const uint8_t* p) {
        if (idx >= pixels) return;
        uint8_t* o = rgba.data() + idx * 4;
        if (gray) { o[0] = o[1] = o[2] = p[0]; o[3] = 255; }
        else if (bytesPer == 3) { o[0] = p[2]; o[1] = p[1]; o[2] = p[0]; o[3] = 255; }
        else { o[0] = p[2]; o[1] = p[1]; o[2] = p[0]; o[3] = p[3]; }
    };

    size_t idx = 0;
    if (!rle) {
        if (pos + pixels * size_t(bytesPer) > data.size()) return false;
        for (size_t i = 0; i < pixels; ++i) putPixel(i, data.data() + pos + i * bytesPer);
    } else {
        size_t p = pos;
        while (idx < pixels && p < data.size()) {
            uint8_t hdr = data[p++];
            int run = (hdr & 0x7f) + 1;
            bool raw = !(hdr & 0x80);
            if (raw) {
                for (int k = 0; k < run && idx < pixels; ++k) {
                    if (p + bytesPer > data.size()) return false;
                    putPixel(idx++, data.data() + p);
                    p += bytesPer;
                }
            } else {
                if (p + bytesPer > data.size()) return false;
                for (int k = 0; k < run && idx < pixels; ++k) putPixel(idx++, data.data() + p);
                p += bytesPer;
            }
        }
    }
    // origin: bit5 of descriptor means top-first
    bool topFirst = (desc & 0x20) != 0;
    bool rightToLeft = (desc & 0x10) != 0;
    Level l;
    l.width = width; l.height = height; l.rgba = std::move(rgba);
    if (!topFirst) flipVertical(l);
    if (rightToLeft) {
        for (uint32_t y = 0; y < l.height; ++y) {
            uint8_t* row = l.rgba.data() + size_t(y) * l.width * 4;
            for (uint32_t x = 0; x < l.width / 2; ++x) {
                for (int k = 0; k < 4; ++k) std::swap(row[x * 4 + k], row[(l.width - 1 - x) * 4 + k]);
            }
        }
    }
    out = std::move(l);
    (void)cmapFirst;
    return true;
}

bool readTgaFile(const std::string& path, Level& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return readTga(data, out);
}

// ---------- DDS ----------

namespace {
uint32_t rd32(const uint8_t* p, size_t o) { return Reader::u32_at(p, o); }

constexpr uint32_t kDdsMagic = 0x20534444;  // 'DDS '
constexpr uint32_t kDdpfFourCC = 0x4;
constexpr uint32_t kDdpfRgb = 0x40;
constexpr uint32_t kDdpfLuminance = 0x20000;
constexpr uint32_t kDdpfAlphaPixels = 0x1;
constexpr uint32_t kCubemap = 0x200;
constexpr uint32_t kCubemapAllFaces = 0xFE00;
constexpr uint32_t kFourCC_DXT1 = 0x31545844;  // 'DXT1'
constexpr uint32_t kFourCC_DXT3 = 0x33545844;
constexpr uint32_t kFourCC_DXT5 = 0x35545844;
constexpr uint32_t kFourCC_ATI1 = 0x31495441;
constexpr uint32_t kFourCC_ATI2 = 0x32495441;
constexpr uint32_t kFourCC_BC4U = 0x55344342;  // 'BC4U'
constexpr uint32_t kFourCC_BC5U = 0x55354342;
}  // namespace

bool readDds(const std::vector<uint8_t>& data, std::vector<Level>& mips, bool keepCompressed, uint32_t* outGlFormat) {
    if (data.size() < 128) return false;
    if (rd32(data.data(), 0) != kDdsMagic) return false;
    uint32_t hdrSize = rd32(data.data(), 4);
    if (hdrSize != 124) return false;
    uint32_t height = rd32(data.data(), 12);
    uint32_t width = rd32(data.data(), 16);
    uint32_t mipCount = rd32(data.data(), 28);
    if (mipCount == 0) mipCount = 1;
    uint32_t pfFlags = rd32(data.data(), 80);
    uint32_t fourCC = rd32(data.data(), 84);
    uint32_t rgbBitCount = rd32(data.data(), 88);
    uint32_t rMask = rd32(data.data(), 92);
    uint32_t gMask = rd32(data.data(), 96);
    uint32_t bMask = rd32(data.data(), 100);
    uint32_t aMask = rd32(data.data(), 104);
    uint32_t caps2 = rd32(data.data(), 112);
    if (width == 0 || height == 0) return false;

    bool compressed = (pfFlags & kDdpfFourCC) != 0;
    TexFormat fmt = TexFormat::Unknown;
    size_t blockBytes = 0;
    uint32_t glFormat = 0;
    if (compressed) {
        if (fourCC == kFourCC_DXT1) { fmt = TexFormat::Dxt1; blockBytes = 8; glFormat = 0x83F1; }
        else if (fourCC == kFourCC_DXT3) { fmt = TexFormat::Dxt3; blockBytes = 16; glFormat = 0x83F2; }
        else if (fourCC == kFourCC_DXT5) { fmt = TexFormat::Dxt5; blockBytes = 16; glFormat = 0x83F3; }
        else if (fourCC == kFourCC_ATI1 || fourCC == kFourCC_BC4U) { fmt = TexFormat::Ati1n; blockBytes = 8; glFormat = 0x8DBB; }
        else if (fourCC == kFourCC_ATI2 || fourCC == kFourCC_BC5U) { fmt = TexFormat::Ati2n; blockBytes = 16; glFormat = 0x8DBD; }
        else return false;
    } else if (pfFlags & kDdpfRgb) {
        fmt = TexFormat::Xrgb8;  // uncompressed; converted below
        if (rgbBitCount == 32) fmt = TexFormat::Argb8;
    } else if (pfFlags & kDdpfLuminance) {
        fmt = TexFormat::L8;
    } else return false;

    size_t pos = 128;
    // pick which decode
    for (uint32_t mip = 0; mip < mipCount; ++mip) {
        uint32_t w = std::max(1u, width >> mip);
        uint32_t h = std::max(1u, height >> mip);
        size_t n;
        if (compressed) n = levelSizeDXT(w, h, blockBytes);
        else if (fmt == TexFormat::L8) n = size_t(w) * h;
        else n = size_t(w) * h * (rgbBitCount / 8);
        if (pos + n > data.size()) break;
        const uint8_t* src = data.data() + pos;
        Level lvl; lvl.width = w; lvl.height = h;
        if (compressed) {
            if (keepCompressed && (w % 4 == 0) && (h % 4 == 0)) {
                lvl.compressed = true;
                lvl.glFormat = glFormat;
                lvl.blocks.assign(src, src + n);
            } else if (fmt == TexFormat::Dxt1) { lvl.rgba.resize(size_t(w) * h * 4); decodeDxt1(src, w, h, lvl.rgba.data()); }
            else if (fmt == TexFormat::Dxt3) { lvl.rgba.resize(size_t(w) * h * 4); decodeDxt3(src, w, h, lvl.rgba.data()); }
            else if (fmt == TexFormat::Dxt5) { lvl.rgba.resize(size_t(w) * h * 4); decodeDxt5(src, w, h, lvl.rgba.data()); }
            else if (fmt == TexFormat::Ati1n) { lvl.rgba.resize(size_t(w) * h * 4); decodeAti1n(src, w, h, lvl.rgba.data()); }
            else if (fmt == TexFormat::Ati2n) { lvl.rgba.resize(size_t(w) * h * 4); decodeAti2n(src, w, h, lvl.rgba.data()); }
        } else if (fmt == TexFormat::L8) {
            lvl.rgba.resize(size_t(w) * h * 4);
            for (size_t i = 0; i < size_t(w) * h; ++i) { uint8_t v = src[i]; lvl.rgba[i * 4] = v; lvl.rgba[i * 4 + 1] = v; lvl.rgba[i * 4 + 2] = v; lvl.rgba[i * 4 + 3] = 255; }
        } else {
            // uncompressed 24/32 bit; assume BGR(A)
            size_t px = size_t(w) * h;
            size_t bytes = rgbBitCount / 8;
            lvl.rgba.resize(px * 4);
            bool hasAlpha = bytes == 4 && (aMask != 0 || (pfFlags & kDdpfAlphaPixels));
            for (size_t i = 0; i < px; ++i) {
                const uint8_t* p = src + i * bytes;
                if (bytes == 4) {
                    // masks: BGRA typical
                    lvl.rgba[i * 4] = p[2]; lvl.rgba[i * 4 + 1] = p[1]; lvl.rgba[i * 4 + 2] = p[0]; lvl.rgba[i * 4 + 3] = hasAlpha ? p[3] : 255;
                } else {
                    lvl.rgba[i * 4] = p[2]; lvl.rgba[i * 4 + 1] = p[1]; lvl.rgba[i * 4 + 2] = p[0]; lvl.rgba[i * 4 + 3] = 255;
                }
            }
        }
        mips.push_back(std::move(lvl));
        pos += n;
    }
    if (mips.empty()) return false;
    (void)caps2; (void)rMask; (void)gMask; (void)bMask; (void)kCubemap; (void)kCubemapAllFaces;
    if (outGlFormat) *outGlFormat = glFormat;
    return true;
}

bool readDdsFile(const std::string& path, std::vector<Level>& mips, bool keepCompressed, uint32_t* outGlFormat) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return readDds(data, mips, keepCompressed, outGlFormat);
}

}  // namespace sushi
