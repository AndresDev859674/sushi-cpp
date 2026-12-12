#include "archive.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

#include <zlib.h>

#include "reader.hpp"

#if defined(__linux__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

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
    uint32_t v; std::memcpy(&v, p + o, 4); return v;
}

}  // namespace

void Archive::open(const std::vector<uint8_t>& zipBytes) { open(std::vector<uint8_t>(zipBytes)); }

void Archive::open(std::vector<uint8_t>&& zipBytes) {
    release();
    bytes_ = std::move(zipBytes);
    parse();
}

void Archive::openFile(const std::string& path) {
    release();
#if defined(__linux__)
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd >= 0) {
        struct stat st{};
        if (::fstat(fd, &st) == 0 && st.st_size > 0) {
            void* p = ::mmap(nullptr, size_t(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0);
            if (p != MAP_FAILED) {
                mapped_ = static_cast<const uint8_t*>(p);
                mappedSize_ = size_t(st.st_size);
                ::close(fd);
                parse();
                return;
            }
        }
        ::close(fd);
    }
#endif
    open(readFileBytes(path));
}

void Archive::release() {
#if defined(__linux__)
    if (mapped_) { ::munmap(const_cast<uint8_t*>(mapped_), mappedSize_); mapped_ = nullptr; mappedSize_ = 0; }
#endif
    bytes_.clear();
    bytes_.shrink_to_fit();
    entries_.clear();
}

void Archive::parse() {
    entries_.clear();
    const uint8_t* data = source();
    size_t len = sourceSize();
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
        Entry e;
        e.method = rd16(data, p + 10);
        e.compressed = rd32(data, p + 20);
        e.uncompressed = rd32(data, p + 24);
        uint16_t nameLen = rd16(data, p + 28);
        uint16_t extraLen = rd16(data, p + 30);
        uint16_t commentLen = rd16(data, p + 32);
        uint32_t localOff = rd32(data, p + 42);
        if (p + 46 + nameLen > len) throw Error("zip: bad name");
        std::string name(reinterpret_cast<const char*>(data + p + 46), nameLen);
        p += 46 + nameLen + extraLen + commentLen;

        bool isDir = !name.empty() && (name.back() == '/' || name.back() == '\\');
        if (isDir) continue;

        if (size_t(localOff) + 30 > len || rd32(data, localOff) != 0x04034b50u) throw Error("zip: bad local header");
        uint16_t lnameLen = rd16(data, localOff + 26);
        uint16_t lextraLen = rd16(data, localOff + 28);
        e.body = size_t(localOff) + 30 + lnameLen + lextraLen;
        if (e.body + e.compressed > len) throw Error("zip: truncated data");
        entries_[archiveKey(name)] = e;
    }
}

void Archive::dropPages(size_t at, size_t len) const {
#if defined(__linux__)
    if (!mapped_ || len == 0) return;
    long page = ::sysconf(_SC_PAGESIZE);
    if (page <= 0) return;
    size_t start = at & ~size_t(page - 1);
    size_t end = (at + len + size_t(page) - 1) & ~size_t(page - 1);
    if (end > mappedSize_) end = mappedSize_;
    if (end > start) ::madvise(const_cast<uint8_t*>(mapped_ + start), end - start, MADV_DONTNEED);
#else
    (void)at; (void)len;
#endif
}

bool Archive::contains(const std::string& name) const { return entries_.find(archiveKey(name)) != entries_.end(); }

bool Archive::read(const std::string& name, std::vector<uint8_t>& out) const {
    auto it = entries_.find(archiveKey(name));
    if (it == entries_.end()) return false;
    const Entry& e = it->second;
    const uint8_t* body = source() + e.body;
    out.clear();
    if (e.method == 0) {  // stored
        out.assign(body, body + e.compressed);
    } else if (e.method == 8) {  // deflate
        out.resize(e.uncompressed);
        bool ok = inflateRaw(body, e.compressed, out.data(), e.uncompressed);
        if (!ok) {
            // try streaming inflate fallback
            z_stream strm{};
            strm.next_in = const_cast<Bytef*>(body);
            strm.avail_in = e.compressed;
            strm.next_out = out.data();
            strm.avail_out = e.uncompressed;
            if (inflateInit2(&strm, -MAX_WBITS) == Z_OK) {
                int ret = inflate(&strm, Z_FINISH);
                inflateEnd(&strm);
                ok = ret == Z_STREAM_END || ret == Z_OK;
            }
        }
        if (!ok) throw Error("zip: inflate failed for " + name);
    } else {
        throw Error("zip: unsupported method " + std::to_string(e.method) + " for " + name);
    }
    // The mapped copy of this file is no longer needed. Under memory pressure
    // the pages can go; the file stays the source for later re-reads.
    dropPages(e.body, e.compressed);
    return true;
}

std::vector<std::string> Archive::names() const {
    std::vector<std::string> out;
    out.reserve(entries_.size());
    for (const auto& kv : entries_) out.push_back(kv.first);
    return out;
}

}  // namespace sushi
