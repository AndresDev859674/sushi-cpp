#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sushi {

// The demo's files: an original Sushi.ati (ordinary ZIP with deflate).
// Names are matched case-insensitively with either slash; leading `./` etc. stripped.
//
// Files are decompressed on demand, so an archive does not keep every file
// decompressed in memory. `open` copies the ZIP bytes; `openFile` maps the file
// read-only on Linux and drops pages after use. Call `release` when loading is
// done to free the ZIP data.
class Archive {
public:
    Archive() = default;
    explicit Archive(const std::vector<uint8_t>& zipBytes) { open(zipBytes); }

    void open(const std::vector<uint8_t>& zipBytes);
    void open(std::vector<uint8_t>&& zipBytes);
    // Read-only map of a file (Linux); falls back to reading it into memory.
    void openFile(const std::string& path);
    // Free the ZIP data and file table. Further reads fail.
    void release();

    bool contains(const std::string& name) const;
    // Decompress one file into `out`. False when the archive has no such file.
    bool read(const std::string& name, std::vector<uint8_t>& out) const;
    std::vector<std::string> names() const;
    size_t size() const { return entries_.size(); }

private:
    struct Entry {
        uint16_t method = 0;
        uint32_t compressed = 0;
        uint32_t uncompressed = 0;
        size_t body = 0;   // offset of the file data in source()
    };

    const uint8_t* source() const { return mapped_ ? mapped_ : bytes_.data(); }
    size_t sourceSize() const { return mapped_ ? mappedSize_ : bytes_.size(); }
    void parse();
    void dropPages(size_t at, size_t len) const;

    std::vector<uint8_t> bytes_;   // ZIP when read into memory
    const uint8_t* mapped_ = nullptr;
    size_t mappedSize_ = 0;
    std::map<std::string, Entry> entries_;   // keyed normalized
};

std::string archiveKey(const std::string& name);
bool inflateRaw(const uint8_t* in, size_t inLen, uint8_t* out, size_t outLen);  // zlib raw inflate
std::vector<uint8_t> readFileBytes(const std::string& path);

}  // namespace sushi
