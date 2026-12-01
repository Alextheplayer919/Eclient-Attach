#pragma once
// Experimental bridge between baritone-core and the pinned Android client.
// World and game objects are bound only during a game tick.
#ifdef ECLIENT_COMBAT_LAB
#include "pf/controller.hpp"
#include "pf/cache.hpp"
#include "pf/toolinfo.hpp"
#include "movement_input.h"
#include "chat_commands.h"
#include <atomic>
#include <mutex>
#include <string>
#include <memory>
namespace eclient_baritone {
static std::atomic<bool> enabled{false};
static std::atomic<int> editRequest{0};
static std::mutex commandMutex;
static std::string pending, status="Idle";
static std::atomic<float> walkStrength{1.f};
static eclient_baritone_input::Axes requested;
static std::string normalise(const std::string& n){
    if(n.empty())return "minecraft:air";
    auto p=n.find(':');if(p!=std::string::npos)return n;
    if(n.rfind("tile.",0)==0)return "minecraft:"+n.substr(5);
    return "minecraft:"+n;
}
static vec3_ti native(const BlockPos& p){return {p.x,p.y,p.z};}
class Source final : public PFBlockSource {
public:
    ::BlockSource* region=nullptr;
    std::string blockAt(const BlockPos& pos) const override {
        if(!region || pos.y < -64 || pos.y > 319)return "minecraft:bedrock";
        Block* b=region->getBlock(native(pos));if(!b)return "minecraft:bedrock";
        if(b->isAir())return "minecraft:air";
        BlockType* type=b->getBlockTypeClassCustom();if(!type)return "minecraft:bedrock";
        const auto& name=*reinterpret_cast<const std::string*>(reinterpret_cast<const char*>(type)+8);
        return normalise(name);
    }
};
class Executor final : public BotExecutor {
public:
    LocalPlayer* player=nullptr;GameMode* game=nullptr;void* ci=nullptr;::BlockSource* region=nullptr;
    const std::vector<Mob*>* actors=nullptr;bool breaking=false, moving=false;BlockPos target{};
    int oldSlot=-1, toolSlot=-1;
    BlockPos position()const override {
        if(!player || !player->getPosition())return {};
        auto* p=player->getPosition();return {int(std::floor(p->x)),int(std::floor(p->y-1.62f)),int(std::floor(p->z))};
    }
    void* inventory()const{return player?eclient_gatyo::inventory(player):nullptr;}
    int selected()const{if(!player)return -1;auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(player)+1392);return pi?*reinterpret_cast<int*>(pi+16):-1;}
    void select(int n){if(!player || !inventory() || n<0 || n>=9)return;auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(player)+1392);if(!pi)return;*reinterpret_cast<int*>(pi+16)=n;eclient_gatyo::sendEquipment(player,ci,inventory(),n);}
    bool moveTo(const BlockPos& to) override {
        if(!player || !player->getPosition() || !player->getRotation())return false;
        auto* p=player->getPosition();
        float dx=to.x+.5f-p->x,dz=to.z+.5f-p->z,d=std::sqrt(dx*dx+dz*dz);
        float feet=p->y-1.62f;
        if(d<.23f && std::abs(feet-to.y)<.8f){stopMovement();return true;}
        requested=eclient_baritone_input::toward(dx,dz,player->getRotation()->y,
                                                to.y>feet+.35f,walkStrength.load());
        moving=requested.active;
        return false;
    }
    void stopMovement(){requested={};moving=false;}
    void lookAt(const BlockPos& p)override{
        if(!player || !player->getPosition() || !player->getRotation())return;
        auto* eye=player->getPosition();float x=p.x+.5f-eye->x,y=p.y+.5f-eye->y,z=p.z+.5f-eye->z;
        float d=std::sqrt(x*x+y*y+z*z);if(d<.001f)return;
        float yaw=-std::atan2(x,z)*57.2957795f,pitch=-std::asin(std::clamp(y/d,-1.f,1.f))*57.2957795f;
        player->setRotationX(pitch);player->setRotationY(yaw);player->setYHeadRot(yaw);
    }
    unsigned char face(const BlockPos& p)const {
        auto q=position();int dx=q.x-p.x,dy=q.y-p.y,dz=q.z-p.z;
        if(std::abs(dy)>std::abs(dx) && std::abs(dy)>std::abs(dz))return dy>0?1:0;
        if(std::abs(dx)>std::abs(dz))return dx>0?5:4;
        return dz>0?3:2;
    }
    void startBreak(const BlockPos& p)override{
        if(!game || !player)return;target=p;
        if(region){Source s;s.region=region;BlockRegistry registry;const auto& traits=registry.traits(s.blockAt(p));auto items=inventoryItems();auto best=bestToolFor(traits,items);void* inv=inventory();
            if(inv && best.known){for(int i=0;i<9;++i){auto info=toolInfoFor(normalise(eclient_autouse::itemName(eclient_gatyo::slot(inv,i))));if(info.known && info.type==best.type && info.tier==best.tier){oldSlot=selected();toolSlot=i;if(i!=oldSlot)select(i);break;}}}}
        auto pos=native(p);bool destroyed=false;
        using Start=bool(*)(void*,const void*,unsigned char,bool*);
        eclient_gatyo::fn<Start>(0xccc0bb8)(game,&pos,face(p),&destroyed);breaking=true;
        eclient_console::log.add("Baritone: break attempt %d %d %d",p.x,p.y,p.z);
    }
    void stopBreak()override{
        if(breaking && game){using Stop=void(*)(void*,const void*);auto p=native(target);eclient_gatyo::fn<Stop>(0xccc2258)(game,&p);}
        if(oldSlot>=0 && toolSlot>=0 && selected()==toolSlot && oldSlot!=toolSlot)select(oldSlot);
        oldSlot=toolSlot=-1;breaking=false;
    }
    bool isBreaking(const BlockPos& p)const override{return breaking && target==p;}
    void tick()override{
        if(!breaking || !game || !player || !player->getPosition())return;
        auto p=native(target);bool destroyed=false;using Continue=bool(*)(void*,const void*,unsigned char,const vec3_t*,bool*);
        eclient_gatyo::fn<Continue>(0xccc1890)(game,&p,face(target),player->getPosition(),&destroyed);
    }
    int countItems(const std::string& id)const override{
        void* inv=inventory();if(!inv)return 0;int count=0;
        for(int i=0;i<36;i++){void* st=eclient_gatyo::slot(inv,i);const char* n=eclient_autouse::itemName(st);if(*n && normalise(n)==id)count+=eclient_autouse::count(st);}return count;
    }
    std::vector<std::string> inventoryItems()const override{
        std::vector<std::string> out;void* inv=inventory();if(!inv)return out;
        // Only hotbar tools/blocks are directly selectable by the adapter.
        for(int i=0;i<9;i++){const char* n=eclient_autouse::itemName(eclient_gatyo::slot(inv,i));if(*n)out.push_back(normalise(n));}return out;
    }
    std::vector<BlockPos> itemPositions(const std::string&)const override{
        std::vector<BlockPos> out;if(!actors)return out;
        // ItemActor type 64; its stack identity is not yet mapped, so the core
        // still verifies progress by the requested inventory count.
        for(auto* a:*actors){if(!a || a==player || a->getEntityTypeId()!=64)continue;auto* p=a->getPosition();if(p)out.push_back({int(std::floor(p->x)),int(std::floor(p->y)),int(std::floor(p->z))});}return out;
    }
    bool placeBlock(const BlockPos& at,const BlockPos& against,const std::string& id)override{
        if(!game || !player || !region || !inventory())return false;
        auto existing=region->getBlock(native(at));if(existing && !existing->isAir())return true;
        int old=selected(),slot=-1;for(int i=0;i<9;i++){auto* s=eclient_gatyo::slot(inventory(),i);auto n=eclient_autouse::itemName(s);if(*n && normalise(n)==id){slot=i;break;}}
        if(slot<0 || old<0 || old>=9)return false;
        int dx=at.x-against.x,dy=at.y-against.y,dz=at.z-against.z;
        int f=dy==1?1:dy==-1?0:dx==1?5:dx==-1?4:dz==1?3:dz==-1?2:-1;if(f<0)return false;
        if(slot!=old)select(slot);auto clicked=native(against);
        eclient_gatyo::fn<void(*)(void*,const void*,unsigned char,bool)>(0xccc22a4)(game,&clicked,static_cast<unsigned char>(f),false);
        if(slot!=old)select(old);eclient_console::log.add("Baritone: placement attempted");return true;
    }
    bool deposit(const BlockPos&,const std::string&,int)override{
        eclient_console::log.add("Baritone: container deposit not mapped");return false;
    }
};
static Source source;
static CachingBlockSource cache(source,64);
static BlockRegistry registry;
static BlockWorld world(cache,registry);
static Executor executor;
static TaskContext context(world,executor);
static std::unique_ptr<BotController> bot;
static std::string getStatus(){std::lock_guard<std::mutex> lock(commandMutex);return status;}
static void submit(const std::string& text){std::lock_guard<std::mutex> lock(commandMutex);if(text.size()<=256)pending=text;}
static void setStatus(const std::string& text){std::lock_guard<std::mutex> lock(commandMutex);status=text;}
// Hook outgoing PacketSender::send before serialization. The type check is the
// known TextPacket::write vtable slot, not a guess based on arbitrary packet data.
static eclient_baritone_chat::Queue chatQueue;
using SendPacket=void(*)(void*,void*);
static SendPacket originalSend=nullptr;
static void outgoingPacket(void* sender,void* packet){
    if(packet && !panic){
        std::uintptr_t vtable=0,write=0;
        if(eclient::fly2::probe::read(reinterpret_cast<std::uintptr_t>(packet),vtable) &&
           eclient::fly2::probe::read(vtable+7*sizeof(void*),write) &&
           write==eclient_gatyo::base()+0xa4a7a20){
            auto* data=static_cast<char*>(packet);
            if(static_cast<unsigned char>(data[44])==1){
                const auto& message=*reinterpret_cast<const std::string*>(data+72);
                if(eclient_baritone_chat::isCommand(message)){chatQueue.push(message);return;}
            }
        }
    }
    if(originalSend)originalSend(sender,packet);
}
static void installChat(void* ci){
#if defined(__aarch64__)
    if(originalSend || !ci)return;
    std::uintptr_t vtable=0,getSender=0,senderVtable=0,send=0;
    auto addr=reinterpret_cast<std::uintptr_t>(ci);
    if(!eclient::fly2::probe::read(addr,vtable) || !eclient::fly2::probe::read(vtable+2400,getSender) || !getSender)return;
    auto sender=reinterpret_cast<void*(*)(void*)>(getSender)(ci);if(!sender)return;
    if(!eclient::fly2::probe::read(reinterpret_cast<std::uintptr_t>(sender),senderVtable) ||
       !eclient::fly2::probe::read(senderVtable+24,send) || !send)return;
    A64HookFunction(reinterpret_cast<void*>(send),reinterpret_cast<void*>(outgoingPacket),reinterpret_cast<void**>(&originalSend));
    eclient_console::log.add("Baritone: chat hook %s",originalSend?"installed":"failed");
#endif
}
static void say(LocalPlayer* player,const std::string& text){if(player)player->displayClientMessage("[E-Client] "+text,"");}
static void help(LocalPlayer* player){
    say(player,"Baritone commands (local):");
    say(player,"#on / #off - enable or pause; #stop - clear tasks; #status - current task.");
    say(player,"#goto <x> <y> <z> - walk near coordinates.");
    say(player,"#mine <block> [count] - mine and collect; #chop <log> [count] - chop trees.");
    say(player,"#valuable <minimum value> [count] - mine valuable blocks; #help - this list.");
    say(player,"Example: #mine diamond_ore 3. Movement and mining are experimental.");
}

// Override candidate MoveInputComponent axes only during the original player
// tick; restore untouched fields afterwards. No velocity or position writes.
struct InputOverride { std::uintptr_t move=0; float oldX=0,oldY=0,newX=0,newY=0; std::uint8_t oldJump=0,newJump=0; bool applied=false; };
template<class T> static bool writeInput(std::uintptr_t addr,const T& value){
    iovec local{const_cast<T*>(&value),sizeof(T)},remote{reinterpret_cast<void*>(addr),sizeof(T)};
    return syscall(__NR_process_vm_writev,getpid(),&local,1,&remote,1,0)==static_cast<ssize_t>(sizeof(T));
}
static InputOverride beginInput(LocalPlayer* p){
    InputOverride saved;
    if(!enabled.load() || !p || !requested.active)return saved;
    eclient::fly2::probe::Raw sample;
    if(!eclient::fly2::probe::sample(reinterpret_cast<std::uintptr_t>(p),sample)){
        static bool warned=false;if(!warned){warned=true;eclient_console::log.add("Baritone: movement input unavailable");}return saved;
    }
    // Let the player's joystick take priority instead of fighting manual input.
    if(std::abs(sample.snapshot.input.strafe)>.08f || std::abs(sample.snapshot.input.forward)>.08f)return saved;
    saved.move=eclient::fly2::probe::component(reinterpret_cast<std::uintptr_t>(p));
    if(!saved.move)return saved;
    saved.oldX=sample.snapshot.input.strafe;saved.oldY=sample.snapshot.input.forward;
    saved.oldJump=static_cast<std::uint8_t>(sample.jump);
    saved.newX=requested.strafe;saved.newY=requested.forward;
    saved.newJump=static_cast<std::uint8_t>(requested.jump || saved.oldJump);
    bool x=writeInput(saved.move+0x58,saved.newX);
    bool y=x && writeInput(saved.move+0x5c,saved.newY);
    bool j=y && writeInput(saved.move+0x98,saved.newJump);
    if(!j){if(y)writeInput(saved.move+0x5c,saved.oldY);if(x)writeInput(saved.move+0x58,saved.oldX);
        static bool warned=false;if(!warned){warned=true;eclient_console::log.add("Baritone: movement input write failed");}return {};}
    saved.applied=true;
    static bool reported=false;if(!reported){reported=true;eclient_console::log.add("Baritone: candidate movement input applied (device validation needed)");}
    return saved;
}
template<class T> static void restoreInput(std::uintptr_t addr,T before,T injected){
    T current;if(eclient::fly2::probe::read(addr,current) && current==injected)writeInput(addr,before);
}
static void endInput(LocalPlayer* p,const InputOverride& s){
    if(!s.applied || !p || eclient::fly2::probe::component(reinterpret_cast<std::uintptr_t>(p))!=s.move)return;
    restoreInput(s.move+0x58,s.oldX,s.newX);restoreInput(s.move+0x5c,s.oldY,s.newY);restoreInput(s.move+0x98,s.oldJump,s.newJump);
}
static void resetWorld(){
    enabled.store(false);bot.reset();cache.clear();chatQueue.clear();executor.breaking=false;executor.moving=false;executor.oldSlot=executor.toolSlot=-1;
    executor.player=nullptr;executor.game=nullptr;executor.region=nullptr;executor.actors=nullptr;source.region=nullptr;requested={};
    std::lock_guard<std::mutex> lock(commandMutex);pending.clear();status="Idle";
}
static void tick(LocalPlayer* p,GameMode* gm,::BlockSource* region,void* ci,const std::vector<Mob*>& actors){
    if(!p || !gm || !region || !p->getPosition()){resetWorld();return;}
    requested={};
    executor.player=p;executor.game=gm;executor.region=region;executor.ci=ci;executor.actors=&actors;source.region=region;
    if(!bot)bot=std::make_unique<BotController>();
    installChat(ci);
    auto rejected=chatQueue.takeRejected();if(rejected)say(p,"Command too long or queue full; please retry.");
    std::string chat=chatQueue.pop();
    if(!chat.empty()){
        auto parsed=parseCommand(chat);
        if(parsed.kind==Command::Kind::Help){help(p);setStatus("Help shown in chat");}
        else if(parsed.kind==Command::Kind::Unknown){say(p,"Error: "+parsed.error+". Type #help for commands.");}
        else if(!enabled.load() && (parsed.kind==Command::Kind::Mine || parsed.kind==Command::Kind::Chop || parsed.kind==Command::Kind::Valuable || parsed.kind==Command::Kind::Goto)){
            say(p,"Baritone is disabled. Type #on first (or enable it in ClickGUI).");
        }else{
            if(parsed.kind==Command::Kind::On)enabled.store(true);
            auto reply=parsed.kind==Command::Kind::Status?bot->status(context):bot->handle(chat,context);
            setStatus(reply);say(p,reply);eclient_console::log.add("Baritone: %s",reply.c_str());
        }
    }
    std::string command;{std::lock_guard<std::mutex> lock(commandMutex);command.swap(pending);}
    if(!command.empty()) {auto reply=bot->handle(command,context);setStatus(reply);eclient_console::log.add("Baritone: %s",reply.c_str());}
    if(!enabled.load() || !bot->enabled() || bot->idle()){
        executor.stopBreak();executor.stopMovement();
        if(!enabled.load() && !bot->idle()){bot->handle("#stop",context);setStatus("Stopped");}
    }else{
        // Invalidate between ticks so actual world changes cannot remain cached.
        cache.clear();context.pathSettings.maxNodes=12000;
        TaskState result=bot->tick(context);executor.tick();
        if(result!=TaskState::Running){executor.stopBreak();executor.stopMovement();if(result==TaskState::Failed)bot->handle("#stop",context);setStatus(result==TaskState::Success?"Task complete":"Task failed");say(p,result==TaskState::Success?"Task complete":"Task failed");eclient_console::log.add("Baritone: %s",result==TaskState::Success?"task complete":"task failed");}
    }
    executor.player=nullptr;executor.game=nullptr;executor.region=nullptr;executor.actors=nullptr;source.region=nullptr;
}
static void ui(){
    bool b=enabled.load();if(ImGui::Checkbox("Baritone automation (experimental)",&b))enabled.store(b);
    float strength=walkStrength.load();if(ImGui::SliderFloat("Movement input##baritone",&strength,.2f,1.f,"%.2f"))walkStrength.store(strength);
    if(ImGui::Button("Enter Baritone command"))editRequest.store(1);
    if(ImGui::Button("Stop Baritone")){submit("#stop");enabled.store(false);}
    ImGui::TextWrapped("%s",getStatus().c_str());
    ImGui::TextWrapped("Commands: #goto x y z, #mine block count, #chop log count, #valuable min count, #status, #stop. Experimental: test in a backup world. Container deposit is not mapped; dropped item types cannot yet be distinguished.");
}
}
#endif
