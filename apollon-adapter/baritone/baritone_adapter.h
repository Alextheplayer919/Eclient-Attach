#pragma once
// Experimental bridge between baritone-core and the pinned Android client.
// World and game objects are bound only during a game tick.
#ifdef ECLIENT_COMBAT_LAB
#include "pf/controller.hpp"
#include "pf/cache.hpp"
#include "pf/toolinfo.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <memory>
namespace eclient_baritone {
static std::atomic<bool> enabled{false};
static std::atomic<int> editRequest{0};
static std::mutex commandMutex;
static std::string pending, status="Idle";
static std::atomic<float> walkSpeed{.16f};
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
        if(!player || !player->getPosition())return false;
        auto* p=player->getPosition();auto* v=reinterpret_cast<vec3_t*>(reinterpret_cast<char*>(p)+24);
        float dx=to.x+.5f-p->x,dz=to.z+.5f-p->z,d=std::sqrt(dx*dx+dz*dz);
        float feet=p->y-1.62f;
        if(d<.23f && std::abs(feet-to.y)<.8f){if(moving){v->x=0;v->z=0;}moving=false;return true;}
        if(d>.001f){float speed=std::min(walkSpeed.load(),d*.5f);v->x=dx/d*speed;v->z=dz/d*speed;moving=true;}
        if(to.y>feet+.35f && std::abs(v->y)<.15f)v->y=.42f;
        return false;
    }
    void stopMovement(){if(moving && player && player->getPosition()){auto* v=reinterpret_cast<vec3_t*>(reinterpret_cast<char*>(player->getPosition())+24);v->x=0;v->z=0;}moving=false;}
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
static void resetWorld(){
    enabled.store(false);bot.reset();cache.clear();executor.breaking=false;executor.moving=false;executor.oldSlot=executor.toolSlot=-1;
    executor.player=nullptr;executor.game=nullptr;executor.region=nullptr;executor.actors=nullptr;source.region=nullptr;
    std::lock_guard<std::mutex> lock(commandMutex);pending.clear();status="Idle";
}
static void tick(LocalPlayer* p,GameMode* gm,::BlockSource* region,void* ci,const std::vector<Mob*>& actors){
    if(!p || !gm || !region || !p->getPosition()){resetWorld();return;}
    executor.player=p;executor.game=gm;executor.region=region;executor.ci=ci;executor.actors=&actors;source.region=region;
    if(!bot)bot=std::make_unique<BotController>();
    std::string command;{std::lock_guard<std::mutex> lock(commandMutex);command.swap(pending);}
    if(!command.empty()) {auto reply=bot->handle(command,context);setStatus(reply);eclient_console::log.add("Baritone: %s",reply.c_str());}
    if(!enabled.load() || !bot->enabled() || bot->idle()){
        executor.stopBreak();executor.stopMovement();
        if(!enabled.load() && !bot->idle()){bot->handle("#stop",context);setStatus("Stopped");}
    }else{
        // Invalidate between ticks so actual world changes cannot remain cached.
        cache.clear();context.pathSettings.maxNodes=12000;
        TaskState result=bot->tick(context);executor.tick();
        if(result!=TaskState::Running){executor.stopBreak();executor.stopMovement();if(result==TaskState::Failed)bot->handle("#stop",context);setStatus(result==TaskState::Success?"Task complete":"Task failed");eclient_console::log.add("Baritone: %s",result==TaskState::Success?"task complete":"task failed");}
    }
    executor.player=nullptr;executor.game=nullptr;executor.region=nullptr;executor.actors=nullptr;source.region=nullptr;
}
static void ui(){
    bool b=enabled.load();if(ImGui::Checkbox("Baritone automation (experimental)",&b))enabled.store(b);
    float speed=walkSpeed.load();if(ImGui::SliderFloat("Walking speed##baritone",&speed,.05f,.4f,"%.2f"))walkSpeed.store(speed);
    if(ImGui::Button("Enter Baritone command"))editRequest.store(1);
    if(ImGui::Button("Stop Baritone")){submit("#stop");enabled.store(false);}
    ImGui::TextWrapped("%s",getStatus().c_str());
    ImGui::TextWrapped("Commands: #goto x y z, #mine block count, #chop log count, #valuable min count, #status, #stop. Experimental: test in a backup world. Container deposit is not mapped; dropped item types cannot yet be distinguished.");
}
}
#endif
