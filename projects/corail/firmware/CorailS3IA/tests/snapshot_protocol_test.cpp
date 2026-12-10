#include "snapshot_protocol.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace corail::snapshot;
Command line(CommandParser &parser, const char *text)
{
    Command last = Command::NONE;
    while (*text) {
        const Command event = parser.feed(static_cast<unsigned char>(*text++));
        if (event != Command::NONE) last = event;
    }
    return last;
}
int main()
{
    CommandParser parser;
    assert(line(parser, "SN") == Command::NONE);
    assert(line(parser, "AP\n") == Command::SNAP);
    assert(line(parser, "\r\n") == Command::NONE);
    assert(line(parser, " snap \r\n") == Command::SNAP);
    assert(line(parser, "SNAP 2\n") == Command::UNKNOWN);
    assert(line(parser, "12345678901234567890\n") == Command::TOO_LONG);
    assert(line(parser, "SNAP\n") == Command::SNAP);
    parser.feed(0); assert(line(parser, "SNAP\n") == Command::TOO_LONG);
    assert(line(parser, "SNAP\n") == Command::SNAP);
    unsigned commands = 0;
    for (unsigned char value : "SNAP\nSNAP\n") if (parser.feed(value) == Command::SNAP) ++commands;
    assert(commands == 2); // scheduling accepts only one; parser has no queue
    const char *plain[] = {"", "f", "fo", "foo", "foob", "fooba", "foobar"};
    const char *encoded[] = {"", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"};
    char out[16];
    for (unsigned i = 0; i < 7; ++i) {
        const auto n = base64(reinterpret_cast<const uint8_t *>(plain[i]), std::strlen(plain[i]), out, sizeof(out));
        assert(n == std::strlen(encoded[i]) && !std::strcmp(out, encoded[i]));
    }
    assert(base64(reinterpret_cast<const uint8_t *>("foo"), 3, out, 4) == 0);
    assert(base64(nullptr, 1, out, sizeof(out)) == 0);
    uint32_t crc = 0xffffffffU;
    for (const char *p = "123456789"; *p; ++p) crc = crc32_byte(crc, uint8_t(*p));
    assert((crc ^ 0xffffffffU) == 0xcbf43926U);
    assert(dequantize(0) == 0 && dequantize(1) == 2 && dequantize(64) == 128 && dequantize(127) == 253);
    assert(dequantize(-128) == 0);
    static_assert(BASE64_BYTES == 65536 && IMAGE_BYTES == 49152 && CHUNK_BYTES == 192);
    std::puts("PASS SNAP fragmented/CRLF/invalid/overflow command recovery, RFC4648 base64/padding/capacity, CRC32 standard vector, dequantization and payload limits");
}
