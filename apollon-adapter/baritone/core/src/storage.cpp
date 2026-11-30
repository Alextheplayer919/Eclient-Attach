#include "pf/storage.hpp"

#include <initializer_list>
#include <string_view>

namespace {

std::string bare(const std::string& id) {
    const std::size_t colon = id.find(':');
    return colon == std::string::npos ? id : id.substr(colon + 1);
}

bool endsWith(const std::string& value, std::string_view suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isAny(const std::string& value, std::initializer_list<std::string_view> names) {
    for (const std::string_view name : names) {
        if (value == name) return true;
    }
    return false;
}

}  // namespace

bool isContainerBlock(const std::string& blockId) {
    const std::string name = bare(blockId);
    if (endsWith(name, "_shulker_box")) return true;
    return isAny(name, {"chest", "trapped_chest", "ender_chest", "barrel", "furnace",
                        "blast_furnace", "smoker", "hopper", "dispenser", "dropper",
                        "brewing_stand", "decorated_pot", "crafter", "lectern", "jukebox",
                        "campfire", "soul_campfire", "cauldron", "composter", "beacon",
                        "enchanting_table", "chiseled_bookshelf", "vault", "trial_spawner"});
}
