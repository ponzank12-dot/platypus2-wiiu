#include "level_loader.hpp"
#include <fstream>

namespace p2 {

// Explicit little-endian read so Wii U (PowerPC Big-Endian) loads PC .dat files accurately.
static int32_t read_le32(const uint8_t* p) {
    uint32_t u = static_cast<uint32_t>(p[0])
               | (static_cast<uint32_t>(p[1]) << 8)
               | (static_cast<uint32_t>(p[2]) << 16)
               | (static_cast<uint32_t>(p[3]) << 24);
    return static_cast<int32_t>(u);
}

bool LevelData::load(const std::string& path, int index) {
    level_index = index;
    commands.clear();

    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return false;

    const std::streamsize sz = ifs.tellg();
    if (sz <= 0 || (sz % 40) != 0) return false;

    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) return false;

    const size_t count = buf.size() / 40;
    commands.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* r = buf.data() + i * 40;
        LevelCommand cmd;
        cmd.delay  = read_le32(r + 0);
        cmd.opcode = read_le32(r + 4);
        for (int k = 0; k < 8; ++k) {
            cmd.p[k] = read_le32(r + 8 + k * 4);
        }
        commands.push_back(cmd);
    }
    return true;
}

} // namespace p2
