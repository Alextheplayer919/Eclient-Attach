#include "pf/command.hpp"

#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace {

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return text.substr(begin, end - begin);
}

std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> parts;
    std::istringstream stream(text);
    std::string part;
    while (stream >> part) parts.push_back(part);
    return parts;
}

bool toInt(const std::string& text, int& out) {
    char* end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0') return false;
    out = static_cast<int>(value);
    return true;
}

bool toDouble(const std::string& text, double& out) {
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0') return false;
    out = value;
    return true;
}

std::string normaliseBlock(const std::string& name) {
    if (name.find(':') != std::string::npos) return name;
    return "minecraft:" + name;
}

}  // namespace

std::string helpText() {
    return "commands: #mine <block> [count] | #chop <log> [count] | "
           "#valuable <min> [count] | #goto <x> <y> <z> | #status | #stop | #on | #off | #help";
}

Command parseCommand(const std::string& line) {
    Command command;
    std::string text = trim(line);
    if (!text.empty() && text[0] == '#') text = trim(text.substr(1));

    const std::vector<std::string> parts = split(text);
    if (parts.empty()) {
        command.error = "empty command";
        return command;
    }

    const std::string& verb = parts[0];
    if (verb == "help") {
        command.kind = Command::Kind::Help;
    } else if (verb == "status") {
        command.kind = Command::Kind::Status;
    } else if (verb == "on") {
        command.kind = Command::Kind::On;
    } else if (verb == "off") {
        command.kind = Command::Kind::Off;
    } else if (verb == "stop") {
        command.kind = Command::Kind::Stop;
    } else if (verb == "mine" || verb == "chop") {
        if (parts.size() < 2) {
            command.error = "usage: #" + verb + " <block> [count]";
            return command;
        }
        int count = 1;
        if (parts.size() >= 3 && (!toInt(parts[2], count) || count <= 0)) {
            command.error = "count must be a positive integer";
            return command;
        }
        command.kind = verb == "mine" ? Command::Kind::Mine : Command::Kind::Chop;
        command.argument = parts[1];
        command.blockId = normaliseBlock(parts[1]);
        command.count = count;
    } else if (verb == "valuable") {
        double value = 0.0;
        if (parts.size() < 2 || !toDouble(parts[1], value) || value <= 0.0) {
            command.error = "usage: #valuable <minValue> [count]";
            return command;
        }
        int count = 1;
        if (parts.size() >= 3 && (!toInt(parts[2], count) || count <= 0)) {
            command.error = "count must be a positive integer";
            return command;
        }
        command.kind = Command::Kind::Valuable;
        command.value = value;
        command.count = count;
    } else if (verb == "goto") {
        int x = 0;
        int y = 0;
        int z = 0;
        if (parts.size() < 4 || !toInt(parts[1], x) || !toInt(parts[2], y) || !toInt(parts[3], z)) {
            command.error = "usage: #goto <x> <y> <z>";
            return command;
        }
        command.kind = Command::Kind::Goto;
        command.target = BlockPos(x, y, z);
    } else {
        command.error = "unknown command '" + verb + "'";
    }
    return command;
}
