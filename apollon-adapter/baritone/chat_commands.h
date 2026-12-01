#pragma once
#include <string>
#include <deque>
#include <mutex>
namespace eclient_baritone_chat {
// Only locally entered # commands; ordinary chat and server slash commands pass through.
inline bool isCommand(const std::string& text) { return !text.empty() && text[0]=='#'; }
class Queue {
    std::mutex mutex;
    std::deque<std::string> lines;
    unsigned rejected=0;
public:
    void push(const std::string& text) {
        std::lock_guard<std::mutex> lock(mutex);
        if(text.size()>256 || lines.size()>=16){++rejected;return;}
        lines.push_back(text);
    }
    std::string pop() {
        std::lock_guard<std::mutex> lock(mutex);
        if(lines.empty())return {};
        auto result=lines.front();lines.pop_front();return result;
    }
    unsigned takeRejected(){std::lock_guard<std::mutex> lock(mutex);auto n=rejected;rejected=0;return n;}
    void clear(){std::lock_guard<std::mutex> lock(mutex);lines.clear();rejected=0;}
};
}
