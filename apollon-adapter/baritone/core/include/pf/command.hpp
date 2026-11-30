#pragma once

#include <string>

#include "pf/blockpos.hpp"

// A chat-style command line: `#mine oak_log 4`, `#goto 10 64 -20`, ...
struct Command {
    enum class Kind { Help, Status, On, Off, Stop, Mine, Chop, Valuable, Goto, Unknown };

    Kind kind = Kind::Unknown;
    std::string blockId;      // normalised to minecraft:<name>
    std::string argument;     // original text for the block argument
    int count = 1;
    double value = 0.0;       // #valuable threshold
    BlockPos target;
    std::string error;        // set when kind == Unknown
};

// Accepts the line with or without the leading '#'. Unknown input comes back as
// Kind::Unknown with a human-readable `error`.
Command parseCommand(const std::string& line);

std::string helpText();
