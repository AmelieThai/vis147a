#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace corail::snapshot {
constexpr std::size_t IMAGE_BYTES = 128 * 128 * 3;
constexpr std::size_t BASE64_BYTES = (IMAGE_BYTES + 2) / 3 * 4;
constexpr std::size_t CHUNK_BYTES = 192;
constexpr unsigned MAX_REQUESTS = 16;
constexpr std::size_t MAX_POLL_BYTES = 64;
static_assert(BASE64_BYTES <= 65536, "Snapshot payload limit");
static_assert(IMAGE_BYTES % CHUNK_BYTES == 0, "Complete fixed-size lines");

enum class Command { NONE, SNAP, UNKNOWN, TOO_LONG };
class CommandParser {
    char line_[16]{};
    std::size_t size_ = 0;
    bool discard_ = false;
public:
    void reset() { size_ = 0; discard_ = false; }
    Command feed(unsigned char value)
    {
        if (value == '\r' || value == '\n') {
            if (discard_) { reset(); return Command::TOO_LONG; }
            std::size_t first = 0, end = size_;
            while (first < end && (line_[first] == ' ' || line_[first] == '\t')) ++first;
            while (end > first && (line_[end - 1] == ' ' || line_[end - 1] == '\t')) --end;
            const bool empty = end == first;
            const bool snap = end - first == 4 && !std::memcmp(line_ + first, "SNAP", 4);
            reset();
            return empty ? Command::NONE : snap ? Command::SNAP : Command::UNKNOWN;
        }
        if (discard_) return Command::NONE;
        if ((value < 32 && value != '\t') || value > 126 || size_ == sizeof(line_) - 1) {
            discard_ = true;
            return Command::NONE;
        }
        line_[size_++] = value >= 'a' && value <= 'z' ? char(value - 'a' + 'A') : char(value);
        return Command::NONE;
    }
};

inline std::size_t base64(const uint8_t *data, std::size_t size, char *out, std::size_t capacity)
{
    static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (!out || (size && !data) || size > IMAGE_BYTES) return 0;
    const std::size_t required = (size + 2) / 3 * 4;
    if (capacity <= required) return 0; // include NUL, never partial output
    std::size_t written = 0;
    for (std::size_t at = 0; at < size; at += 3) {
        const uint32_t bits = (uint32_t(data[at]) << 16) |
            (at + 1 < size ? uint32_t(data[at + 1]) << 8 : 0) |
            (at + 2 < size ? data[at + 2] : 0);
        out[written++] = alphabet[(bits >> 18) & 63];
        out[written++] = alphabet[(bits >> 12) & 63];
        out[written++] = at + 1 < size ? alphabet[(bits >> 6) & 63] : '=';
        out[written++] = at + 2 < size ? alphabet[bits & 63] : '=';
    }
    out[written] = 0;
    return written;
}

inline uint8_t dequantize(int8_t value)
{
    // Visualization of actual model INT8(-7), NOT the pre-quantized camera RGB.
    // q=127 becomes253; quantization has already lost original255/254 details.
    return uint8_t((std::clamp(int(value), 0, 127) * 255 + 64) / 128);
}
inline uint32_t crc32_byte(uint32_t state, uint8_t value)
{
    state ^= value;
    for (unsigned bit = 0; bit < 8; ++bit)
        state = (state >> 1) ^ (state & 1 ? 0xedb88320U : 0);
    return state;
}
inline uint32_t image_crc32(const int8_t *quantized)
{
    uint32_t state = 0xffffffffU;
    for (std::size_t i = 0; i < IMAGE_BYTES; ++i) state = crc32_byte(state, dequantize(quantized[i]));
    return state ^ 0xffffffffU;
}
} // namespace corail::snapshot
