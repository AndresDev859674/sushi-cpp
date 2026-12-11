#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace sushi {

class Error : public std::runtime_error {
public:
    explicit Error(const std::string& what) : std::runtime_error(what) {}
};

// Little-endian cursor over a byte slice, matching sushi-formats reader.rs.
class Reader {
public:
    Reader(const uint8_t* data, size_t len) : data_(data), len_(len) {}
    explicit Reader(const std::vector<uint8_t>& v) : data_(v.data()), len_(v.size()) {}

    size_t pos() const { return pos_; }
    size_t len() const { return len_; }
    size_t remaining() const { return len_ - pos_; }
    bool atEnd() const { return pos_ == len_; }

    uint8_t u8() { return bytes(1)[0]; }
    uint16_t u16() {
        const uint8_t* b = bytes(2);
        return uint16_t(b[0]) | (uint16_t(b[1]) << 8);
    }
    uint32_t u32() {
        const uint8_t* b = bytes(4);
        uint32_t v;
        std::memcpy(&v, b, 4);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        v = __builtin_bswap32(v);
#endif
        return v;
    }
    float f32() {
        uint32_t bits = u32();
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
    }
    double f64() {
        const uint8_t* b = bytes(8);
        double v;
        // little-endian only; all Sushi targets are little-endian
        std::memcpy(&v, b, 8);
        return v;
    }

    const uint8_t* bytes(size_t n);
    std::vector<uint8_t> vec(size_t n);
    void skip(size_t n) { (void)bytes(n); }

    // A count field: the engine treats it as signed and skips when < 1.
    int32_t rawCount() { return int32_t(u32()); }
    size_t count() {
        int32_t n = rawCount();
        return n > 0 ? size_t(n) : 0;
    }
    size_t countFrom(uint32_t raw) const {
        int32_t n = int32_t(raw);
        return n > 0 ? size_t(n) : 0;
    }

    // Fixed-size records.
    std::vector<const uint8_t*> records(size_t n, size_t stride);
    std::vector<uint32_t> u32s(size_t n);
    std::vector<uint16_t> u16s(size_t n);
    std::vector<float> f32s(size_t n);
    // 32 bits each if the count's top bit is set, else 16. `count` includes no top bit strip handling here.
    std::vector<uint32_t> indices(uint32_t countField);

    // Length-prefixed string (shader header encoding).
    std::string pstring();
    void magic(size_t size, const char* want);

    [[noreturn]] void fail(const std::string& what) const;

    // Helpers matching sushi-formats.
    static uint32_t u32_at(const uint8_t* b, size_t o);
    static float f32_at(const uint8_t* b, size_t o);
    static size_t count_at(const uint8_t* b, size_t o);
    static std::string cstr(const uint8_t* b, size_t maxLen);

private:
    const uint8_t* data_;
    size_t len_;
    size_t pos_ = 0;
};

inline uint32_t Reader::u32_at(const uint8_t* b, size_t o) {
    uint32_t v;
    std::memcpy(&v, b + o, 4);
    return v;
}
inline float Reader::f32_at(const uint8_t* b, size_t o) {
    uint32_t bits = u32_at(b, o);
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}
inline size_t Reader::count_at(const uint8_t* b, size_t o) {
    int32_t n = int32_t(u32_at(b, o));
    return n > 0 ? size_t(n) : 0;
}
inline std::string Reader::cstr(const uint8_t* b, size_t maxLen) {
    size_t n = 0;
    while (n < maxLen && b[n] != 0) ++n;
    return std::string(reinterpret_cast<const char*>(b), n);
}

}  // namespace sushi
