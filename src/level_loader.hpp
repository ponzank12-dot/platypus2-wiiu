#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace p2 {

// One 40-byte record from Platypus.2/data/levels/level*.dat
// Always stored on disk as 10 little-endian int32 values.
struct LevelCommand {
    int32_t delay = 0;   // [0] ticks to wait before/after command
    int32_t opcode = 0;  // [1] command opcode (1..29)
    int32_t p[8] = {0};  // [2..9] parameters
};

struct LevelData {
    int level_index = 0;
    std::vector<LevelCommand> commands;
    bool load(const std::string& path, int index);
};

} // namespace p2
