#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace common {

// Standard CRC32 algorithm (IEEE 802.3)
inline uint32_t calculate_crc32(std::string_view data) {
    uint32_t crc = 0xFFFFFFFF;
    for (char c : data) {
        crc ^= static_cast<uint8_t>(c);
        for (int i = 0; i < 8; ++i) {
            crc = (crc >> 1) ^ (0xEDB88320 & (-(crc & 1)));
        }
    }
    return ~crc;
}

} // namespace common
