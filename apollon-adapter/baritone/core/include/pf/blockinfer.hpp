#pragma once

#include <string>

#include "pf/blockinfo.hpp"

// Best-effort traits for a block id that is not in the curated table. Hardness
// and tool cannot be read off a name reliably, so the rules cover the naming
// families that matter (liquids, plants, logs, ores, stone, glass, wool, ...)
// and fall back to "solid, hardness 1.0, any tool".
BlockTraits inferBlockTraits(const std::string& id);
