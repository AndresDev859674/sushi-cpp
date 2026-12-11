#include "reader.hpp"

namespace sushi {

[[noreturn]] void Reader::fail(const std::string& what) const {
    throw Error("at 0x" + ([&] { char b[32]; std::snprintf(b, sizeof b, "%zx", pos_); return std::string(b); })() +
                ": " + what);
}

const uint8_t* Reader::bytes(size_t n) {
    if (n > len_ - pos_) {
        size_t want = n;
        throw Error("read of " + std::to_string(want) + " bytes at 0x" + [&] { char b[32]; std::snprintf(b, sizeof b, "%zx", pos_); return std::string(b); }() +
                    " passes end 0x" + [&] { char b[32]; std::snprintf(b, sizeof b, "%zx", len_); return std::string(b); }());
    }
    const uint8_t* p = data_ + pos_;
    pos_ += n;
    return p;
}

std::vector<uint8_t> Reader::vec(size_t n) {
    const uint8_t* p = bytes(n);
    return std::vector<uint8_t>(p, p + n);
}

std::vector<const uint8_t*> Reader::records(size_t n, size_t stride) {
    if (stride == 0) stride = 1;
    if (n > (len_ - pos_) / stride) fail("record table size overflow");
    std::vector<const uint8_t*> out;
    out.reserve(n);
    const uint8_t* base = bytes(n * stride);
    for (size_t i = 0; i < n; ++i) out.push_back(base + i * stride);
    return out;
}

std::vector<uint32_t> Reader::u32s(size_t n) {
    std::vector<uint32_t> out;
    out.reserve(n);
    if (n > (len_ - pos_) / 4) fail("u32 table size overflow");
    const uint8_t* base = bytes(n * 4);
    for (size_t i = 0; i < n; ++i) out.push_back(u32_at(base, i * 4));
    return out;
}

std::vector<uint16_t> Reader::u16s(size_t n) {
    std::vector<uint16_t> out;
    out.reserve(n);
    if (n > (len_ - pos_) / 2) fail("u16 table size overflow");
    const uint8_t* base = bytes(n * 2);
    for (size_t i = 0; i < n; ++i) out.push_back(uint16_t(base[i * 2] | (uint16_t(base[i * 2 + 1]) << 8)));
    return out;
}

std::vector<float> Reader::f32s(size_t n) {
    std::vector<float> out;
    out.reserve(n);
    if (n > (len_ - pos_) / 4) fail("f32 table size overflow");
    const uint8_t* base = bytes(n * 4);
    for (size_t i = 0; i < n; ++i) out.push_back(f32_at(base, i * 4));
    return out;
}

std::vector<uint32_t> Reader::indices(uint32_t countField) {
    size_t n = size_t(countField & 0x7fffffffu);
    if (countField >> 31) return u32s(n);
    std::vector<uint32_t> out;
    out.reserve(n);
    std::vector<uint16_t> shorts = u16s(n);
    for (uint16_t v : shorts) out.push_back(uint32_t(v));
    return out;
}

std::string Reader::pstring() {
    size_t n = count();
    const uint8_t* p = bytes(n);
    std::string out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) out.push_back(char(p[i]));
    return out;
}

void Reader::magic(size_t size, const char* want) {
    size_t at = pos_;
    const uint8_t* p = bytes(size);
    std::string got = cstr(p, size);
    if (got != want) {
        pos_ = at;
        throw Error("at 0x" + [&] { char b[32]; std::snprintf(b, sizeof b, "%zx", at); return std::string(b); }() +
                    ": magic \"" + got + "\", expected \"" + want + "\"");
    }
}

}  // namespace sushi
