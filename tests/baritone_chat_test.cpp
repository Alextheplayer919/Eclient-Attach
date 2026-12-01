#include "../apollon-adapter/baritone/chat_commands.h"
#include <cassert>
int main(){
    using namespace eclient_baritone_chat;
    assert(isCommand("#help") && isCommand("#goto 1 2 3"));
    assert(!isCommand("") && !isCommand("hello #help") && !isCommand("/help"));
    Queue q;q.push("#help");q.push("#stop");assert(q.pop()=="#help" && q.pop()=="#stop" && q.pop().empty());
    q.push(std::string(257,'x'));assert(q.takeRejected()==1);
    for(int i=0;i<17;i++){q.push("#help");}assert(q.takeRejected()==1);q.clear();assert(q.pop().empty());
}
