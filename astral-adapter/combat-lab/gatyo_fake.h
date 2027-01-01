#pragma once
// Fake player: a client-side bot used to test combat and visuals, ported from
// the Nibiru (GatoClient-derived) fake player and integrated with this client.
// Two forms: an NPC injected through AddPlayer packets (the normal case) and a
// virtual WorldOverlay fallback when packet creation fails. The server and
// other players never see it. Module name: Fake player. 1.21.111 arm64 only.
#include "fake_simulation.h"
#include "steve_skin.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
namespace astral_pop { inline void PopCounterOnPop(const std::string& name, bool self, bool allowPublic);
                   inline void PopCounterOnDeath(const std::string& name, bool self, bool allowPublic); }
namespace astral_fake {
using namespace astral_fake_sim;
using Handle=void(*)(void*,void*,void*,void*);using Packet=std::shared_ptr<char>;
static std::atomic<void*> callback{nullptr},source{nullptr},npcActor{nullptr};
static std::atomic<int> request{0}, armor{2},protection{4},totemCount{2};
static std::atomic<bool> moving{false},infinite{false},noKnock{false},gapples{true},forceVirtual{false},combat{false},loggedOut{false};
static std::atomic<int> status{0},shownHp{20},shownTotems{2}; // off, waiting, NPC, virtual, dead
static uintptr_t vtables[10]{};static Handle originals[10]{};static int hooks=0;
static std::uint64_t serial=0,runtime=0;static int waitTicks=0,equipKey=-1;static bool enabled=false,npcSent=false,virtualMode=false;
static State sim;static std::mutex mutex;
static bool (*oldAttack)(GameMode*,Actor*,bool)=nullptr;
static std::uint64_t (*oldInput)(ClientInstance*)=nullptr;
static Settings settings(){return {armor.load(),protection.load(),totemCount.load(),infinite.load(),moving.load(),noKnock.load(),gapples.load()};}
// Armor set used by the crystal suite for the fake player's damage model.
static int armorSet(){return armor.load();}
static void capture(void* self,void* src,void* cb,void* packet) {
    source.store(src,std::memory_order_release);callback.store(cb,std::memory_order_release);
    uintptr_t vt=*reinterpret_cast<uintptr_t*>(self);
    for(int i=0;i<hooks;i++)if(vtables[i]==vt){originals[i](self,src,cb,packet);return;}
}
static Packet create(uintptr_t offset) {return astral_gatyo::fn<Packet(*)()>(offset)();}
static void deliver(Packet& packet) {
    auto cb=callback.load(std::memory_order_acquire);auto src=source.load(std::memory_order_acquire);
    if(!packet || !cb)return;
    void* dispatcher=*reinterpret_cast<void**>(packet.get()+0x20);
    if(dispatcher) reinterpret_cast<Handle>((*reinterpret_cast<void***>(dispatcher))[2])(dispatcher,src,cb,&packet);
}
static void event(std::uint8_t id) {
    if(!npcSent || !callback.load())return;
    auto p=create(0x9c1b9b8);if(!p)return;
    std::memcpy(p.get()+48,&runtime,8);p.get()[56]=static_cast<char>(id);
    int zero=0;std::memcpy(p.get()+60,&zero,4);deliver(p);
}
static void notify(int result) {
    if(result==1)event(2);
    if(result==2){event(65);equipKey=-1;astral_pop::PopCounterOnPop("Steve",false,false);astral_console::log.add("Fake player: totem pop, %d remaining",sim.totems);}
    if(result==3){event(3);astral_pop::PopCounterOnDeath("Steve",false,false);astral_console::log.add("Fake player: defeated, respawning in 4 seconds");}
    shownHp.store(int(std::ceil(sim.health)));shownTotems.store(sim.totems);
}
static float heldDamage(LocalPlayer* player) {
    if(!player)return 1;auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(player)+1392);
    auto container=astral_gatyo::inventory(player);if(!pi||!container)return 1;
    int selected=*reinterpret_cast<int*>(pi+16);if(selected<0||selected>8)return 1;
    void* stack=astral_gatyo::slot(container,selected);
    if(!stack||astral_gatyo::fn<bool(*)(void*)>(0xd3e3d80)(stack))return 1;
    void** weak=*reinterpret_cast<void***>(reinterpret_cast<char*>(stack)+8);void* item=weak?*weak:nullptr;
    if(!item)return 1;int damage=reinterpret_cast<int(*)(void*)>((*reinterpret_cast<void***>(item))[37])(item);
    auto* position=player->getPosition();float fall=position?reinterpret_cast<const vec3_t*>(reinterpret_cast<const char*>(position)+24)->y:0;
    return std::max(1,damage)*(fall<-.1f?1.5f:1.f);
}
static bool attack(GameMode* gm,Actor* target,bool arg) {
    if(target && target==npcActor.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> guard(mutex);
        if(enabled && target==npcActor.load()) {
            LocalPlayer* lp=localPlayer;vec3_t* p=lp?lp->getPosition():nullptr;
            if(p)notify(sim.damage(heldDamage(lp),{p->x,p->y,p->z},settings()));
            return true; // Never send the NPC attack to the server. Cancelled: don't track it (matches onAttack's cancel semantics).
        }
    }
    // Custom combat sounds: record the target for hit/kill correlation. The
    // combat-lab build owns this hook, so it forwards here instead of the
    // module installing its own.
    if(target)astral_custom_sounds::NoteAttackActor(target);
    return oldAttack?oldAttack(gm,target,arg):false;
}
static bool solid(BlockSource* region,float x,float y,float z) {
    if(!region)return false;vec3_ti p{int(std::floor(x)),int(std::floor(y)),int(std::floor(z))};
    Block* block=region->getBlock(p);return block && !block->isAir();
}
static bool hitVirtual(LocalPlayer* player) {
    std::lock_guard<std::mutex> guard(mutex);
    if(!enabled || !virtualMode || sim.dead || !player)return false;
    auto* pos=player->getPosition();auto* rotation=player->getRotation();if(!pos||!rotation)return false;
    float pitch=rotation->x*.0174532925f,yaw=rotation->y*.0174532925f;
    float origin[]={pos->x,pos->y,pos->z},dir[]={-std::sin(yaw)*std::cos(pitch),-std::sin(pitch),std::cos(yaw)*std::cos(pitch)};
    float lo[]={sim.feet.x-.4f,sim.feet.y-.1f,sim.feet.z-.4f},hi[]={sim.feet.x+.4f,sim.feet.y+1.9f,sim.feet.z+.4f};
    float tmin=0,tmax=3.5f;
    for(int i=0;i<3;i++){if(std::abs(dir[i])<1e-6f){if(origin[i]<lo[i]||origin[i]>hi[i])return false;continue;}float a=(lo[i]-origin[i])/dir[i],b=(hi[i]-origin[i])/dir[i];if(a>b)std::swap(a,b);tmin=std::max(tmin,a);tmax=std::min(tmax,b);if(tmin>tmax)return false;}
    BlockSource* region=player->getDimensionBlockSource();
    for(float t=.1f;t<tmin;t+=.1f)if(solid(region,origin[0]+dir[0]*t,origin[1]+dir[1]*t,origin[2]+dir[2]*t))return false;
    notify(sim.damage(heldDamage(player),{pos->x,pos->y,pos->z},settings()));player->swing();return true;
}
static std::uint64_t input(ClientInstance* ci) {
    if(!panic && !inMenu && hitVirtual(localPlayer))return 1;
    return oldInput?oldInput(ci):0;
}
static void install() {
    const uintptr_t ztvs[]={0x101ff488,0x10202658,0x101ff908,0x101ff998,0x10200738,0x102007c8,0x101ff518,0x101fff18,0x101ff638,0x101ffab8};
    for(uintptr_t ztv:ztvs) {
        uintptr_t point=getAbsoluteAddress(MineLib,ztv+16),slot=point+2*sizeof(void*);if(!point)continue;
        auto prior=*reinterpret_cast<Handle*>(slot);void* replacement=reinterpret_cast<void*>(capture);
        auto* patch=new MemoryPatch(slot,&replacement,sizeof(replacement));vtables[hooks]=point;originals[hooks]=prior;++hooks;
        if(!patch->Modify()){--hooks;delete patch;continue;}
    }
    A64HookFunction(reinterpret_cast<void*>(getAbsoluteAddress(MineLib,0xccc075c)),reinterpret_cast<void*>(attack),reinterpret_cast<void**>(&oldAttack));
    A64HookFunction(reinterpret_cast<void*>(getAbsoluteAddress(MineLib,0x6462b60)),reinterpret_cast<void*>(input),reinterpret_cast<void**>(&oldInput));
    astral_console::log.add("Fake player hooks: packets %d, attack %s, input %s",hooks,oldAttack?"yes":"no",oldInput?"yes":"no");
}
static void removeNpc() {
    if(npcSent && callback.load()){auto p=create(0x9c1b274);if(p){std::memcpy(p.get()+48,&runtime,8);deliver(p);}}
    npcSent=false;npcActor.store(nullptr);equipKey=-1;
}
static void resetWorld() {
    std::lock_guard<std::mutex> guard(mutex);callback.store(nullptr);source.store(nullptr);npcActor.store(nullptr);
    enabled=npcSent=virtualMode=false;loggedOut.store(false);waitTicks=0;request.store(0);status.store(0);sim=State{};equipKey=-1;
}
static void spawnNpc() {
    runtime=0x0047617479000000ull+(++serial);auto p=create(0x9c1af18);if(!p)return;
    char* d=p.get();*reinterpret_cast<std::string*>(d+72)="Steve";
    std::uint64_t hi=0x5374657665000000ull ^ (serial*0x9e3779b97f4a7c15ull),lo=runtime;
    std::memcpy(d+96,&hi,8);std::memcpy(d+104,&lo,8);std::memcpy(d+112,&runtime,8);std::memcpy(d+120,&runtime,8);
    float xyz[]={sim.feet.x,sim.feet.y,sim.feet.z},velocity[]={0.f,0.f,0.f};std::memcpy(d+152,xyz,sizeof(xyz));std::memcpy(d+164,velocity,sizeof(velocity));
    std::memcpy(d+176,&sim.pitch,4);std::memcpy(d+180,&sim.yaw,4);std::memcpy(d+184,&sim.yaw,4);
    int platform=1,survival=0;std::memcpy(d+1688,&platform,4);std::memcpy(d+1692,&survival,4);
    deliver(p);npcSent=true;waitTicks=0;
    uintptr_t handler=*reinterpret_cast<uintptr_t*>(callback.load())-astral_gatyo::base();
    astral_console::log.add("Fake player: AddPlayer sent, handler +0x%lx (%s)",(unsigned long)handler,handler==0x10046a10?"Legacy":"not Legacy");
}
static void moveNpc() {
    if(!npcSent || !npcActor.load() || !callback.load())return;
    auto p=create(0x9c1afc0);if(!p)return;char* d=p.get()+48;
    std::memcpy(d,&runtime,8);d[8]=(sim.ground?1:0)|(sim.teleportNext?2:0);
    float xyz[]={sim.feet.x,sim.feet.y+1.62f,sim.feet.z};std::memcpy(d+12,xyz,sizeof(xyz));
    auto angle=[](float v){return static_cast<unsigned char>(int(std::lround(v/360.f*256.f)));};
    d[24]=angle(sim.pitch);d[25]=d[26]=angle(sim.yaw);deliver(p);sim.teleportNext=false;
}
static void equip(Actor* npc,const Settings& s) {
    int set=std::clamp(s.armor,0,3),key=set|((s.infinite||sim.totems>0)?4:0);if(key==equipKey)return;
    void* tls=astral_gatyo::fn<void*(*)(void*)>(0xfe12cf0)(reinterpret_cast<void*>(astral_gatyo::base()+0x106704b8));
    void* control=tls?reinterpret_cast<void**>(tls)[1]:nullptr;if(!control || *reinterpret_cast<long*>(reinterpret_cast<char*>(control)+8)<0)return;
    const char* gear[4][5]={{nullptr,nullptr,nullptr,nullptr,nullptr},{"minecraft:iron_helmet","minecraft:iron_chestplate","minecraft:iron_leggings","minecraft:iron_boots","minecraft:iron_sword"},{"minecraft:diamond_helmet","minecraft:diamond_chestplate","minecraft:diamond_leggings","minecraft:diamond_boots","minecraft:diamond_sword"},{"minecraft:netherite_helmet","minecraft:netherite_chestplate","minecraft:netherite_leggings","minecraft:netherite_boots","minecraft:netherite_sword"}};
    auto put=[&](const char* name,const auto& apply){
        void* empty=reinterpret_cast<void*>(astral_gatyo::base()+0x10724d88);if(!name){apply(empty);return;}
        alignas(16) unsigned char stack[0xc0]{};
        astral_gatyo::fn<void*(*)(void*,const char*,size_t,int,int,void*)>(0xd3df728)(stack,name,std::strlen(name),1,0,nullptr);
        apply(astral_gatyo::fn<bool(*)(void*)>(0xd3e3d80)(stack)?empty:stack);
        reinterpret_cast<void(*)(void*)>((*reinterpret_cast<void***>(stack))[0])(stack);
    };
    auto vt=*reinterpret_cast<void***>(npc);
    for(int i=0;i<4;i++)put(gear[set][i],[&](void* stack){reinterpret_cast<void(*)(Actor*,int,void*)>(vt[584/8])(npc,i,stack);});
    auto pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(npc)+1392);
    if(pi)put(gear[set][4],[&](void* stack){astral_gatyo::fn<void(*)(void*,int,void*,std::uint8_t,bool)>(0xce1128c)(pi,0,stack,0,false);});
    put((key&4)?"minecraft:totem_of_undying":nullptr,[&](void* stack){reinterpret_cast<bool(*)(Actor*,int,void*)>(vt[1368/8])(npc,1,stack);});
    equipKey=key;astral_console::log.add("Fake player: applied equipment set %d",set);
}
static void tick(LocalPlayer* player,Level* level,BlockSource* region,vec3_t* pos,const std::vector<Mob*>& actors) {
    if(!player || !level || !pos)return;std::lock_guard<std::mutex> guard(mutex);
    int req=request.exchange(0);Settings s=settings();
    if(req==8)loggedOut.store(!loggedOut.load());
    if(req==2){removeNpc();enabled=virtualMode=false;loggedOut.store(false);status.store(0);astral_console::log.add("Fake player removed");return;}
    if(req==1){
        removeNpc();auto* rot=player->getRotation();float yaw=rot?rot->y:0,rad=yaw*.0174532925f;
        Vec feet{pos->x-std::sin(rad)*3,pos->y-1.62f,pos->z+std::cos(rad)*3};
        for(int i=0;i<24;i++){float y=std::floor(pos->y-.62f)-i;if(solid(region,feet.x,y,feet.z)){feet.y=y+1;break;}}
        sim.reset(feet,s);enabled=true;virtualMode=forceVirtual.load();loggedOut.store(false);waitTicks=0;shownHp.store(20);shownTotems.store(sim.totems);
        astral_console::log.add("Fake player: spawn at %.1f %.1f %.1f (%s)",feet.x,feet.y,feet.z,virtualMode?"forced virtual":"NPC first");
    }
    if(!enabled)return;
    if(loggedOut.load()) { // left the world: NPC and overlay gone, nothing is sent
        if(npcSent)removeNpc();
        npcActor.store(nullptr);shownHp.store(0);shownTotems.store(0);status.store(5);
        return;
    }
    if(req==4)sim.throwPearl({pos->x,pos->y,pos->z});
    if(req==3)notify(sim.damage(heldDamage(player),{pos->x,pos->y,pos->z},s,true));
    else if(combat.load() && !sim.dead && ++sim.combatTick>=14){sim.combatTick=0;notify(sim.damage(heldDamage(player),{pos->x,pos->y,pos->z},s,false));}
    if(sim.dead){++sim.dead;if(sim.dead>80){removeNpc();sim.reset(sim.center,s);virtualMode=forceVirtual.load();waitTicks=0;astral_console::log.add("Fake player: respawn");}}
    else {
        sim.healthTick(s);sim.pearlTick([&](float x,float y,float z){return solid(region,x,y,z);});sim.physics(s,[&](float x,float y,float z){return solid(region,x,y,z);});
        float dx=pos->x-sim.feet.x,dy=pos->y-(sim.feet.y+1.62f),dz=pos->z-sim.feet.z;
        sim.yaw=std::atan2(-dx,dz)*57.2957795f;sim.pitch=-std::atan2(dy,std::max(.01f,std::sqrt(dx*dx+dz*dz)))*57.2957795f;
        std::vector<Crystal> current;
        for(Mob* a:actors){if(!a||a->getEntityTypeId()!=71)continue;auto* p=a->getPosition();if(!p)continue;float x=p->x-sim.feet.x,z=p->z-sim.feet.z;if(x*x+z*z<256)current.push_back({reinterpret_cast<std::uintptr_t>(a),{p->x,p->y,p->z}});}
        for(const auto& old:sim.crystals){bool exists=false;for(const auto& c:current)if(c.id==old.id){exists=true;break;}if(!exists)notify(sim.explosion(old.pos,s,[&](float x,float y,float z){return solid(region,x,y,z);}));}
        sim.crystals.swap(current);
    }
    if(sim.dead>20 && npcSent)removeNpc();
    if(!virtualMode && sim.dead<=20) {
        if(!npcSent && callback.load() && oldAttack)spawnNpc();
        if(npcSent){using Find=Actor*(*)(Level*,std::uint64_t,bool);auto lookup=reinterpret_cast<Find>((*reinterpret_cast<void***>(level))[0x1e8/8]);Actor* found=lookup(level,runtime,false);
            if(found){if(!npcActor.exchange(found))astral_console::log.add("Fake player: NPC found");waitTicks=0;equip(found,s);moveNpc();}
            else {npcActor.store(nullptr);if(++waitTicks>20){removeNpc();virtualMode=true;astral_console::log.add("Fake player: NPC not created; virtual fallback");}}
        } else if(++waitTicks>100){virtualMode=true;astral_console::log.add("Fake player: no network handler; virtual fallback");}
    }
    shownHp.store(int(std::ceil(sim.health)));shownTotems.store(sim.totems);
    status.store(sim.dead?4:virtualMode?3:npcActor.load()?2:1);
}
// Borrow only copies, never a native actor outside the game tick.
static bool auraSnapshot(State& out,bool& virtualOut,Actor*& actorOut) {
    std::lock_guard<std::mutex> guard(mutex);
    if(!enabled || sim.dead || loggedOut.load())return false;
    out=sim;virtualOut=virtualMode;actorOut=static_cast<Actor*>(npcActor.load());
    return virtualOut || actorOut;
}
static void auraHit(LocalPlayer* player) {
    std::lock_guard<std::mutex> guard(mutex);
    if(!enabled || !virtualMode || sim.dead || loggedOut.load() || !player)return;
    auto* pos=player->getPosition();if(pos)notify(sim.damage(heldDamage(player),{pos->x,pos->y,pos->z},settings()));
}
static bool target(vec3_t& out) {std::lock_guard<std::mutex> guard(mutex);if(!enabled || sim.dead || loggedOut.load())return false;out={sim.feet.x,sim.feet.y+1.62f,sim.feet.z};return true;}
// Gatyo's 64x64 Steve skin and player-cuboid UVs, rendered into the overlay.
// This uses Astral's camera projection, not Gatyo's in-game GL depth hook.
static GLuint skinTexture() {
    static EGLContext context=EGL_NO_CONTEXT;static GLuint texture=0;
    EGLContext current=eglGetCurrentContext();if(current==EGL_NO_CONTEXT)return 0;
    if(current!=context){context=current;texture=0;}
    if(texture)return texture;
    int w=0,h=0,n=0;auto pixels=stbi_load_from_memory(SteveSkinPng,sizeof(SteveSkinPng),&w,&h,&n,STBI_rgb_alpha);
    if(!pixels)return 0;GLint previous=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);glBindTexture(GL_TEXTURE_2D,previous);stbi_image_free(pixels);
    return texture;
}
static void draw(ImDrawList* list,vec3_t camera,glm::vec2 fov,glm::mat4 matrix) {
    Vec feet;bool visible=false;float yaw=0;int hp=0,tot=0;
    {std::lock_guard<std::mutex> guard(mutex);visible=enabled && virtualMode && sim.dead<=20 && !loggedOut.load();feet=sim.feet;yaw=sim.yaw;hp=int(std::ceil(sim.health));tot=sim.totems;}
    if(!visible || !list || screenWidth<=0 || screenHeight<=0)return;
    GLuint skin=skinTexture();if(!skin)return;
    struct Face {ImVec2 screen[4],uv[4];float depth;ImU32 tint;};std::vector<Face> faces;
    glm::vec3 origin(camera.x,camera.y,camera.z);float r=yaw*.0174532925f,c=std::cos(r),sn=std::sin(r),scale=.9375f/16.0f;
    auto project=[&](glm::vec3 world,ImVec2& out,float& dist){
        glm::vec3 relative=world-origin;float z=glm::dot(glm::vec4(matrix[2].x,matrix[2].y,matrix[2].z,matrix[2].w),glm::vec4(relative,1.f));glm::vec2 p;
        if(!std::isfinite(z)||z>=-.05f||!OWorldToScreen(origin,world,p,fov,glm::vec2(screenWidth,screenHeight),matrix)||!std::isfinite(p.x)||!std::isfinite(p.y))return false;
        out=ImVec2(p.x,p.y);dist+=glm::dot(relative,relative);return true;
    };
    auto cuboid=[&](glm::vec3 lo,glm::vec3 hi,float u,float v,float w,float h,float d){
        float x0=lo.x,x1=hi.x,y0=lo.y,y1=hi.y,z0=lo.z,z1=hi.z;
        struct Raw {glm::vec3 p[4];float uv[4][2];float shade;};
        const Raw raw[]={
            {{{x0,y1,z1},{x1,y1,z1},{x1,y0,z1},{x0,y0,z1}},{{u+d,v+d},{u+d+w,v+d},{u+d+w,v+d+h},{u+d,v+d+h}},.82f},
            {{{x1,y1,z0},{x0,y1,z0},{x0,y0,z0},{x1,y0,z0}},{{u+2*d+w,v+d},{u+2*d+2*w,v+d},{u+2*d+2*w,v+d+h},{u+2*d+w,v+d+h}},.82f},
            {{{x0,y1,z0},{x0,y1,z1},{x0,y0,z1},{x0,y0,z0}},{{u,v+d},{u+d,v+d},{u+d,v+d+h},{u,v+d+h}},.62f},
            {{{x1,y1,z1},{x1,y1,z0},{x1,y0,z0},{x1,y0,z1}},{{u+d+w,v+d},{u+2*d+w,v+d},{u+2*d+w,v+d+h},{u+d+w,v+d+h}},.62f},
            {{{x0,y1,z0},{x1,y1,z0},{x1,y1,z1},{x0,y1,z1}},{{u+d,v},{u+d+w,v},{u+d+w,v+d},{u+d,v+d}},1.f},
            {{{x0,y0,z1},{x1,y0,z1},{x1,y0,z0},{x0,y0,z0}},{{u+d+w,v},{u+d+2*w,v},{u+d+2*w,v+d},{u+d+w,v+d}},.5f}};
        for(const auto& f:raw){Face out{};bool ok=true;for(int i=0;i<4;i++){
            auto p=f.p[i];glm::vec3 world(feet.x+(c*p.x-sn*p.z)*scale,feet.y+p.y*scale,feet.z+(sn*p.x+c*p.z)*scale);
            if(!project(world,out.screen[i],out.depth)){ok=false;break;}out.uv[i]=ImVec2(f.uv[i][0]/64.f,f.uv[i][1]/64.f);}
            int shade=int(f.shade*255);out.tint=IM_COL32(shade,shade,shade,255);if(ok)faces.push_back(out);}
    };
    cuboid({-4,24,-4},{4,32,4},0,0,8,8,8);cuboid({-4,12,-2},{4,24,2},16,16,8,12,4);
    cuboid({-8,12,-2},{-4,24,2},40,16,4,12,4);cuboid({4,12,-2},{8,24,2},32,48,4,12,4);
    cuboid({-4,0,-2},{0,12,2},0,16,4,12,4);cuboid({0,0,-2},{4,12,2},16,48,4,12,4);
    std::sort(faces.begin(),faces.end(),[](const Face& a,const Face& b){return a.depth>b.depth;});
    for(auto& f:faces)list->AddImageQuad((ImTextureID)(intptr_t)skin,f.screen[0],f.screen[1],f.screen[2],f.screen[3],f.uv[0],f.uv[1],f.uv[2],f.uv[3],f.tint);
    ImVec2 head;float depth=0;if(project(glm::vec3(feet.x,feet.y+2.1f,feet.z),head,depth)){
        char label[80];std::snprintf(label,sizeof(label),"Steve  %d HP  %d totems",hp,tot);auto size=ImGui::CalcTextSize(label);list->AddText(ImVec2(head.x-size.x*.5f,head.y-size.y),IM_COL32_WHITE,label);}
}
#include "setting_desc.h"
static void ui() {
    if(ImGui::Button("Spawn / move here"))request.store(1);ImGui::SameLine();if(ImGui::Button("Remove"))request.store(2);ImGui::SameLine();if(ImGui::Button("Hit test"))request.store(3);
    astral_desc("Spawn the fake player here / move / check the hit.");
    if(ImGui::Button("Throw pearl toward me"))request.store(4);
    astral_desc("Throw a pearl aimed at your own position.");
    const char* labels[]={"off","waiting for NPC","NPC","virtual fallback","dead / respawning","logged out"};int st=status.load();ImGui::Text("%s | %d HP | %d totems",labels[std::clamp(st,0,5)],shownHp.load(),shownTotems.load());
    int a=armor.load();const char* sets[]={"None","Iron","Diamond","Netherite"};if(ImGui::Combo("Armor",&a,sets,4))armor.store(a);
    astral_desc("Armor set the fake player wears.");
    int p=protection.load();if(ImGui::SliderInt("Protection",&p,0,4))protection.store(p);
    astral_desc("Protection level on the armor.");
    int t=totemCount.load();if(ImGui::SliderInt("Totems on spawn",&t,0,20))totemCount.store(t);
    astral_desc("Totems the fake player spawns with.");
    bool b=forceVirtual.load();if(ImGui::Checkbox("Force virtual model on next spawn",&b))forceVirtual.store(b);
    astral_desc("Skip the NPC; use the overlay dummy.");
    b=moving.load();if(ImGui::Checkbox("Walk around",&b))moving.store(b);
    astral_desc("Make the fake player wander.");
    b=infinite.load();if(ImGui::Checkbox("Infinite totems",&b))infinite.store(b);
    astral_desc("It never runs out of totems.");
    b=gapples.load();if(ImGui::Checkbox("Golden apples",&b))gapples.store(b);
    astral_desc("It eats gapples when hurt.");
    b=noKnock.load();if(ImGui::Checkbox("No knockback",&b))noKnock.store(b);
    astral_desc("Ignore knockback on the fake player.");
    b=combat.load();if(ImGui::Checkbox("Auto hits (held weapon every 0.7s)",&b))combat.store(b);
    astral_desc("It swings back at you automatically.");
    bool lo=loggedOut.load();
    if(ImGui::Button(lo?"Reconnect":"Log out"))request.store(8);
    astral_desc("Simulate the bot leaving / rejoining.");
    ImGui::TextWrapped("Log out simulates the bot leaving the game (nothing is sent). NPC uses Minecraft's model. If creation fails, a world-anchored overlay dummy appears; aim and attack it. Crystal damage is simulated when a nearby crystal disappears.");
}
}
