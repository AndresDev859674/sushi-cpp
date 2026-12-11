#include "archive.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

#include <zlib.h>

#include "reader.hpp"

namespace sushi {

std::string archiveKey(const std::string& name) {
    std::vector<std::string> parts;
    std::string cur;
    for (char c : name) {
        if (c == '/' || c == '\\') { if (!cur.empty()) { parts.push_back(cur); cur.clear(); } }
        else cur.push_back(char(std::tolower(uint8_t(c))));
    }
    if (!cur.empty()) parts.push_back(cur);
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) { if (i) out.push_back('/'); out += parts[i]; }
    return out;
}

bool inflateRaw(const uint8_t* in, size_t inLen, uint8_t* out, size_t outLen) {
    z_stream strm{};
    strm.next_in = const_cast<Bytef*>(in);
    strm.avail_in = uInt(inLen);
    strm.next_out = out;
    strm.avail_out = uInt(outLen);
    if (inflateInit2(&strm, -MAX_WBITS) != Z_OK) return false;
    int ret = inflate(&strm, Z_FINISH);
    inflateEnd(&strm);
    return ret == Z_STREAM_END || ret == Z_OK;
}

std::vector<uint8_t> readFileBytes(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw Error("cannot open " + path);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

namespace {

uint16_t rd16(const uint8_t* p, size_t o) { return uint16_t(p[o] | (uint16_t(p[o + 1]) << 8)); }
uint32_t rd32(const uint8_t* p, size_t o) {
    uint32_t v; std::memcpy(&v, p + o, 4); return v;  // little-endian target
}

}  // namespace

void Archive::open(const std::vector<uint8_t>& zipBytes) {
    files_.clear();
    const uint8_t* data = zipBytes.data();
    size_t len = zipBytes.size();
    if (len < 22) throw Error("zip: too small");

    // Find End Of Central Directory.
    size_t eocd = len;
    size_t scanBack = len < 65536 + 22 ? len : 65536 + 22;
    for (size_t i = len - 22 + 1; i-- > len - scanBack;) {
        if (rd32(data, i) == 0x06054b50u) { eocd = i; break; }
        if (i == 0) break;
    }
    if (eocd == len) throw Error("zip: no end of central directory");
    uint16_t nentries = rd16(data, eocd + 10);
    uint32_t cdOffset = rd32(data, eocd + 16);
    size_t p = cdOffset;
    for (uint16_t k = 0; k < nentries; ++k) {
        if (p + 46 > len || rd32(data, p) != 0x02014b50u) throw Error("zip: bad central directory");
        uint16_t method = rd16(data, p + 10);
        uint32_t compSize = rd32(data, p + 20);
        uint32_t uncompSize = rd32(data, p + 24);
        uint16_t nameLen = rd16(data, p + 28);
        uint16_t extraLen = rd16(data, p + 30);
        uint16_t commentLen = rd16(data, p + 32);
        uint32_t localOff = rd32(data, p + 42);
        if (p + 46 + nameLen > len) throw Error("zip: bad name");
        std::string name(reinterpret_cast<const char*>(data + p + 46), nameLen);
        p += 46 + nameLen + extraLen + commentLen;

        bool isDir = !name.empty() && (name.back() == '/' || name.back() == '\\');
        if (isDir) continue;

        // local header
        if (size_t(localOff) + 30 > len || rd32(data, localOff) != 0x04034b50u) throw Error("zip: bad local header");
        uint16_t lnameLen = rd16(data, localOff + 26);
        uint16_t lextraLen = rd16(data, localOff + 28);
        size_t bodyAt = size_t(localOff) + 30 + lnameLen + lextraLen;
        if (bodyAt + compSize > len) throw Error("zip: truncated data");
        const uint8_t* body = data + bodyAt;

        std::vector<uint8_t> out;
        if (method == 0) {  // stored
            out.assign(body, body + compSize);
        } else if (method == 8) {  // deflate
            out.resize(uncompSize);
            bool ok = inflateRaw(body, compSize, out.data(), uncompSize);
            if (!ok) {
                // try streaming inflate fallback
                z_stream strm{};
                strm.next_in = const_cast<Bytef*>(body);
                strm.avail_in = compSize;
                strm.next_out = out.data();
                strm.avail_out = uncompSize;
                if (inflateInit2(&strm, -MAX_WBITS) == Z_OK) {
                    inflate(&strm, Z_FINISH);
                    inflateEnd(&strm);
                    ok = true;
                }
            }
            if (!ok) throw Error("zip: inflate failed for " + name);
        } else {
            throw Error("zip: unsupported method " + std::to_string(method) + " for " + name);
        }
        files_[archiveKey(name)] = std::move(out);
    }
}

bool Archive::contains(const std::string& name) const { return files_.find(archiveKey(name)) != files_.end(); }

const std::vector<uint8_t>* Archive::get(const std::string& name) const {
    auto it = files_.find(archiveKey(name));
    return it == files_.end() ? nullptr : &it->second;
}

std::vector<std::string> Archive::names() const {
    std::vector<std::string> out;
    out.reserve(files_.size());
    for (const auto& kv : files_) out.push_back(kv.first);
    return out;
}

}  // namespace sushi
