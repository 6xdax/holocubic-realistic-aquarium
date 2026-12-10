#ifndef USB_MIRROR_CODEC_H
#define USB_MIRROR_CODEC_H

#include <cstddef>
#include <cstdint>

namespace usb_mirror
{
constexpr size_t width = 240;
constexpr size_t height = 240;
constexpr size_t row_bytes = width * 2;
constexpr size_t header_bytes = 13;
constexpr uint8_t magic[] = {'H', 'C', '3', 0x9d};
constexpr uint8_t start_command = 0x1c;
constexpr uint8_t key_command = 0x1d;
constexpr uint8_t next_command = 0x1e;
constexpr uint8_t stop_command = 0x1f;

inline void write16(uint8_t *destination, uint16_t value)
{
    destination[0] = value & 0xff;
    destination[1] = value >> 8;
}

inline uint32_t checksum(const uint8_t *data, size_t size)
{
    uint32_t result = 2166136261u;
    for (size_t index = 0; index < size; ++index)
    {
        result = (result ^ data[index]) * 16777619u;
    }
    return result;
}

// A short row stores triples of run length and little-endian RGB565 color.
// A 480-byte row instead stores the original pixels, for detailed icons.
inline size_t encode_row(const uint16_t *pixels, uint8_t *output)
{
    size_t length = 0;
    for (size_t first = 0; first < width;)
    {
        size_t end = first + 1;
        while (end < width && pixels[end] == pixels[first])
        {
            ++end;
        }
        if (length + 3 >= row_bytes)
        {
            for (size_t x = 0; x < width; ++x)
            {
                write16(output + x * 2, pixels[x]);
            }
            return row_bytes;
        }
        output[length] = end - first;
        write16(output + length + 1, pixels[first]);
        length += 3;
        first = end;
    }
    return length;
}
}

#endif
