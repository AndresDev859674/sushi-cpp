#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sushi {

// The demo's files: an original Sushi.ati (ordinary ZIP with deflate).
// Names are matched case-insensitively with either slash; leading `./` etc. stripped.
class Archive {
public:
    Archive() = default;
    explicit Archive(const std::vector<uint8_t>& zipBytes) { open(zipBytes); }

    void open(const std::vector<uint8_t>& zipBytes);
    bool contains(const std::string& name) const;
    // Returns pointer to decompressed contents or nullptr.
    const std::vector<uint8_t>* get(const std::string& name) const;
    std::vector<std::string> names() const;
    size_t size() const { return files_.size(); }

private:
    std::map<std::string, std::vector<uint8_t>> files_;  // keyed normalized
};

std::string archiveKey(const std::string& name);
bool inflateRaw(const uint8_t* in, size_t inLen, uint8_t* out, size_t outLen);  // zlib raw inflate
std::vector<uint8_t> readFileBytes(const std::string& path);

}  // namespace sushi
