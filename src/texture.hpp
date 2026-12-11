#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "reader.hpp"

namespace sushi {

// Pixel formats in Sushi texture records (+0x100); numbering matches the original.
enum class TexFormat {
    Unknown = -1,
    L8 = 0,
    Argb8 = 3,
    Xrgb8 = 4,
    Dxt1 = 6,
    Dxt5 = 8,
    Abgr16 = 11,      // 16-bit per channel RGBA
    V16u16 = 12,      // two signed 16-bit
    A2r10g10b10 = 14,
    Ati2n = 16,       // BC5: two channels like DXT5 alpha, green first
    S8888 = 15,       // toy-shop: signed four-channel PCA weights (not rendered)
    Ati1n = 19,       // BC4: one channel like DXT5 alpha
    // DDS-only compressed variants:
    Dxt3 = 100,
};

constexpr size_t kTextureRecordSize = 0x1ed;

struct SushiTexture {
    std::string name;
    std::vector<uint8_t> raw;     // 0x1ed
    std::vector<uint8_t> texels;  // all mips, all faces

    TexFormat format() const;
    uint32_t width() const;
    uint32_t height() const;
    uint32_t faces() const;
    bool isCube() const;
    uint32_t faceSize() const;    // +0x1c0
    uint32_t texelCount() const;  // +0x1c4
};

// Split texels into per-face mip chains; pixels decoded to RGBA8.
struct Level {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba;      // w*h*4 when uncompressed
    bool compressed = false;        // raw blocks in `blocks`
    uint32_t glFormat = 0;          // GL compressed internal format when compressed
    std::vector<uint8_t> blocks;    // raw compressed bytes when compressed
    int formatHint = 0;
};

// Split mip chains per face; `decodeBlocks=false` leaves DXT blocks compressed.
std::vector<std::vector<Level>> splitLevels(const SushiTexture& t, bool keepCompressed);
// Decode everything to RGBA8.
std::vector<std::vector<Level>> decode(const SushiTexture& t);

// Compressed level bytes for `fmt`; size of one w x h level.
size_t levelSize(TexFormat fmt, uint32_t w, uint32_t h);
size_t levelSizeDXT(uint32_t w, uint32_t h, size_t bytesPerBlock);  // DDS helpers

// Reads one Sushi texture record + texels from `r`; raw record already consumed? No: reads record.
SushiTexture readSushiTexture(Reader& r, const uint8_t* raw /*0x1ed*/);

// --- DXT (S3TC) CPU decode ---
void decodeDxt1(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba);
void decodeDxt3(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba);
void decodeDxt5(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba);
void decodeAti1n(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba);  // BC4
void decodeAti2n(const uint8_t* data, uint32_t w, uint32_t h, uint8_t* outRgba);  // BC5
uint8_t rampChannel(const uint8_t* b, size_t i);

// --- external file formats ---
// Parse an uncompressed/RLE TGA (type 2/3/10; 24/32-bit or 8-bit gray; origin flip per descriptor).
bool readTga(const std::vector<uint8_t>& data, Level& out);
bool readTgaFile(const std::string& path, Level& out);

// Parse a DDS file: DXT1/DXT3/DXT5 compressed or uncompressed RGBA/RGB/L8; mips; cube optional.
bool readDds(const std::vector<uint8_t>& data, std::vector<Level>& mips /*flattened first face*/, bool keepCompressed,
             uint32_t* outGlFormat = nullptr);
bool readDdsFile(const std::string& path, std::vector<Level>& mips, bool keepCompressed, uint32_t* outGlFormat = nullptr);

// Flip RGBA8 image vertically.
void flipVertical(Level& l);
// Convert BGRA -> RGBA in place.
void bgraToRgba(uint8_t* p, size_t pixels);

}  // namespace sushi
