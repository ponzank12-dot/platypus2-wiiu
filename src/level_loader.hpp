#pragma once
#include <cstdint>
#include <cstdio>
#include <vector>
#include <string>

// Platypus 2 PC level files (data/levels/level0.dat .. level5.dat)
// Consist of fixed 40-byte records: 10 signed 32-bit little-endian integers.
// Wii U (PowerPC 750) is BIG-ENDIAN, so we byte-swap every int32 on load.

struct LevelEvent {
    int32_t frame_or_time;
    int32_t type_id;
    int32_t p[8];
};

static inline int32_t read_le32(const uint8_t* b) {
    uint32_t v = (uint32_t)b[0]
               | ((uint32_t)b[1] << 8)
               | ((uint32_t)b[2] << 16)
               | ((uint32_t)b[3] << 24);
    return static_cast<int32_t>(v);
}

inline std::vector<LevelEvent> load_level_dat(const std::string& path) {
    std::vector<LevelEvent> events;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        return events;
    }

    uint8_t buf[40];
    while (std::fread(buf, 1, sizeof(buf), f) == sizeof(buf)) {
        LevelEvent ev{};
        ev.frame_or_time = read_le32(buf + 0);
        ev.type_id       = read_le32(buf + 4);
        for (int i = 0; i < 8; ++i) {
            ev.p[i] = read_le32(buf + 8 + i * 4);
        }
        events.push_back(ev);
    }

    std::fclose(f);
    return events;
}
