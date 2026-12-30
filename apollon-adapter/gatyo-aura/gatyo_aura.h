#pragma once
// GatoAuraX target/attack adapter and Gatyo's source rotation algorithms.
#include "gatyo_rotation.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
namespace eclient_gatyo_aura {
static std::atomic<bool> enabled{false},moveCamera{true},swingEnabled{true},mobs{false},hurtCheck{false};
// range   — how far away a target is acquired at all (scan radius).
// rotRange — how far away the rotations still lock onto it. Clamped to range.
// reach   — how far away a swing is actually thrown. Bedrock's entity
//           interaction range is ~2.9 blocks in survival (5.6 in creative), so
//           anything past this is a whiff that only hands the opponent a punish.
static std::atomic<float> range{12.f}, rotRange{12.f}, reach{3.0f};
// Melee weapon switching: Full keeps the best melee weapon in the hotbar,
// Silent swaps to it for the hit and swaps back right after. Item choice is a
// documented heuristic - mace outranks axe outranks sword, and tier is ordered
// netherite > diamond > iron > stone > golden > wooden - not vanilla damage
// math. Trident/Rain are not part of this: the weather/sky dependency to pick
// them does not exist in this client, so they were not faked.
#if defined(__aarch64__)
static uintptr_t GaxSwitchBase() { static uintptr_t p=0; if(!p)p=getAbsoluteAddress(MineLib,0); return p; }
template<class T> static T GaxSwitchFn(uintptr_t off) { return reinterpret_cast<T>(GaxSwitchBase()+off); }
static void* GaxSwitchInventory(LocalPlayer* p) {
    auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(p)+1392);
    return pi ? *reinterpret_cast<void**>(pi+184) : nullptr;
}
static void* GaxSwitchSlot(void* container,int index) {
    using Get=void*(*)(void*,int);
    return reinterpret_cast<Get>((*reinterpret_cast<void***>(container))[8])(container,index);
}
static bool GaxSwitchItemId(void* stack,std::string& out) {
    if(!stack) return false;
    if(GaxSwitchFn<bool(*)(void*)>(0xd3e3d80)(stack)) return false;
    void** weak=*reinterpret_cast<void***>(reinterpret_cast<char*>(stack)+8);
    char* item=weak?static_cast<char*>(*weak):nullptr; if(!item) return false;
    const auto& full=*reinterpret_cast<const std::string*>(item+0xf0);
    size_t cut=full.find(':');
    out=full.substr(cut==std::string::npos?0:cut+1);
    return !out.empty();
}
static int GaxNameTier(const std::string& id) {
    if(id.find("netherite")!=std::string::npos) return 60;
    if(id.find("diamond")!=std::string::npos) return 50;
    if(id.find("iron")!=std::string::npos) return 40;
    if(id.find("stone")!=std::string::npos) return 30;
    if(id.find("golden")!=std::string::npos) return 20;
    return 10;  // unknown tier, still melee, lowest priority
}
static int GaxMeleeScore(void* stack) {
    std::string id;
    if(!GaxSwitchItemId(stack,id)) return 0;
    bool mace=id.find("mace")!=std::string::npos;
    bool axe=!mace && id.find("axe")!=std::string::npos;
    bool sword=!mace && !axe && id.find("sword")!=std::string::npos;
    if(!mace && !axe && !sword) return 0;
    int cls=mace?300:(axe?200:100);
    return cls+GaxNameTier(id);
}
static void GaxSwitchSend(LocalPlayer* player,void* ci,void* container,int selected) {
    alignas(16) unsigned char packet[0xa8]{};
    auto rid=GaxSwitchFn<std::uint64_t(*)(Actor*)>(0xc938058)(player);
    void* item=GaxSwitchSlot(container,selected);
    if(!item) item=reinterpret_cast<void*>(GaxSwitchBase()+0x10724d88);
    GaxSwitchFn<void*(*)(void*,std::uint64_t,void*,int,int,int)>(0xa847dd0)(packet,rid,item,selected,selected,0);
    if(ci) {
        void** vt=*reinterpret_cast<void***>(ci);
        void* sender=reinterpret_cast<void*(*)(void*)>(vt[2400/8])(ci);
        if(sender) reinterpret_cast<void(*)(void*,void*)>((*reinterpret_cast<void***>(sender))[24/8])(sender,packet);
        else reinterpret_cast<void(*)(void*,void*)>((*reinterpret_cast<void***>(player))[0x738/8])(player,packet);
    } else reinterpret_cast<void(*)(void*,void*)>((*reinterpret_cast<void***>(player))[0x738/8])(player,packet);
    reinterpret_cast<void(*)(void*)>((*reinterpret_cast<void***>(packet))[0])(packet);
}
static int GaxSwitchWeapon(LocalPlayer* player,void* ci,int mode) {
    void* container=GaxSwitchInventory(player); if(!container) return -1;
    auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(player)+1392); if(!pi) return -1;
    int selected=*reinterpret_cast<int*>(pi+16); if(selected<0 || selected>=9) return -1;
    int bestSlot=-1, bestScore=0;
    for(int i=0;i<9;i++) { int sc=GaxMeleeScore(GaxSwitchSlot(container,i)); if(sc>bestScore) { bestScore=sc; bestSlot=i; } }
    if(bestSlot<0 || bestSlot==selected) return -1;
    *reinterpret_cast<int*>(pi+16)=bestSlot;
    GaxSwitchSend(player,ci,container,bestSlot);
    return mode==2 ? selected : -1;  // Silent: previous slot to restore after the hit
}
static void GaxSwitchRestore(LocalPlayer* player,void* ci,int previous) {
    void* container=GaxSwitchInventory(player); if(!container) return;
    auto* pi=*reinterpret_cast<char**>(reinterpret_cast<char*>(player)+1392); if(!pi) return;
    *reinterpret_cast<int*>(pi+16)=previous;
    GaxSwitchSend(player,ci,container,previous);
}
#else
static int GaxSwitchWeapon(LocalPlayer*,void*,int) { return -1; }
static void GaxSwitchRestore(LocalPlayer*,void*,int) {}
#endif

static std::atomic<float> predictLead{0.15f}, predictSpeed{0.5f}, predictSmooth{0.8f};
static std::atomic<float> predictBlend{0.0f}, backshot{0.0f};
// rotScale scales the aim offsets of every rotation (orbit radius, lateral /
// jitter / corner offsets) without touching their angular speed. 1.0 is the
// original behaviour; raise it to paint a wider circle around the target,
// lower it to tighten the sweep.
static std::atomic<float> rotScale{1.0f};
// Global rotation-speed multiplier applied to every smoothing step (1.0 = the
// engine's own rate). Raise it to turn faster, lower it to be subtler.
static std::atomic<float> rotSpeed{1.0f};
// randomizeHit/hitChance: chance per swing to actually go out, as a percentage.
static std::atomic<bool> randomizeHit{false};
static std::atomic<int> hitChance{100};
// switchMode: 0 Off, 1 Full (keep the best melee weapon), 2 Silent (swap for
// the hit and swap back after). Melee only (sword/axe/mace, tiered by name).
// Heuristic, not vanilla damage values. Trident/Rain are not included: the
// weather/sky dependency to pick them does not exist in this client.
static std::atomic<int> switchMode{0};
// Head-first engine tuning (V2/V3/V4): smoothing (0.05..0.95), per-tick speed
// cap (degrees), body-delay (ticks). The engine sources do not carry these.
static std::atomic<float> hf2Smooth{0.40f}, hf2Speed{22.0f}, hf2Delay{3.0f};
static std::atomic<float> hf3Smooth{0.40f}, hf3Speed{20.0f}, hf3Delay{2.0f};
static std::atomic<float> hf4Smooth{0.35f}, hf4Speed{18.0f}, hf4Delay{2.0f};
// aimSpot picks which body part to aim at: 0 Reach (the hitbox height nearest
// our eye level, the most legitimate reach), 1 Vanilla (keep the mode's own
// pitch), 2 Head, 3 Feet.
static std::atomic<int> aimSpot{0};
static float bodyYaw{0.0f};
static std::atomic<int> interval{1},multiplier{1},rotationMode{GAX_ROT_NONE},targetMode{0};
static GaxRot rotation{};static float headYaw=0;static int tickCount=0;static bool running=false;
struct Published {bool active=false;float pitch=0,yaw=0,head=0;std::chrono::steady_clock::time_point time{};};
static std::mutex publishMutex;static Published published;
static GaxBox fakeBox{},npcBox{};static GaxV3 npcStep{};
alignas(16) static unsigned char fakeMemory[0x400]{};
struct StateVector {vec3_t pos,old,vel;};[[maybe_unused]] static StateVector fakeVector{};[[maybe_unused]] static vec2_t fakeRotation{};static bool fakeReady=false;
static Actor* fakeActor(){return fakeReady?reinterpret_cast<Actor*>(fakeMemory):nullptr;}
static Actor* npcActor=nullptr;
static bool GaxIsFake(Actor* a) {return a && a==fakeActor();}
static bool FakePlayerIsNpc(Actor* a) {return a && a==npcActor;}
static GaxV3 FakePlayerNpcStep(){return npcStep;}
static const GaxBox& FakePlayerNpcBox(){return npcBox;}
static const GaxBox& FakePlayerBox(){return fakeBox;}
static void publish(bool active) {
    std::lock_guard<std::mutex> guard(publishMutex);
    published={active,rotation.x,rotation.y,headYaw,std::chrono::steady_clock::now()};
}
static Published current() {
    std::lock_guard<std::mutex> guard(publishMutex);auto result=published;
    if(!enabled.load() || std::chrono::steady_clock::now()-result.time>std::chrono::milliseconds(500))result.active=false;
    return result;
}
static void reset(){publish(false);running=false;tickCount=0;fakeReady=false;npcActor=nullptr;g_gaxFsTargetYaw.clear();GaxPredictReset();
    g_gaxHf2.clear();g_gaxHf3.clear();g_gaxHf4.clear();g_gaxClTrack.clear();g_gaxHvh.clear();
    g_hf1Seeded=g_hf2Seeded=g_hf3Seeded=g_hf4Seeded=false;g_gaxTickSerial=0;bodyYaw=0.0f;}
static void updateFake() {
    fakeReady=false;npcActor=nullptr;
#ifdef ECLIENT_COMBAT_LAB
    eclient_fake_sim::State state;bool virt=false;Actor* npc=nullptr;
    if(!eclient_fake::auraSnapshot(state,virt,npc))return;
    auto f=state.feet;fakeBox={{f.x-.3f,f.y,f.z-.3f},{f.x+.3f,f.y+1.8f,f.z+.3f}};
    npcBox=fakeBox;npcStep={state.velocity.x,state.velocity.y,state.velocity.z};npcActor=npc;
    if(!virt)return;
    vec3_t eyes{f.x,f.y+1.62f,f.z};fakeVector.old=fakeVector.pos;fakeVector.pos=eyes;
    fakeVector.vel={state.velocity.x,state.velocity.y,state.velocity.z};fakeRotation={state.pitch,state.yaw};
    *reinterpret_cast<StateVector**>(fakeMemory+Fields64::GetPosition)=&fakeVector;
    *reinterpret_cast<vec2_t**>(fakeMemory+Fields64::ActorRotation)=&fakeRotation;
    fakeReady=true;
#endif
}
static void tick(LocalPlayer* player,Level* level,GameMode* game,const std::vector<Mob*>& actors,void* ci=nullptr){
    if(!enabled.load() || panic || inMenu || !player || !level || !game || !GaxValid(player)){
#ifdef ECLIENT_COMBAT_LAB
        if(eclient_gatyo::cpvpActive())eclient_gatyo::cpvpTrack(0,{});
#endif
        if(running)reset();
        return;
    }
    if(!running){running=true;tickCount=0;auto* r=player->getRotation();if(r){rotation={r->x,r->y};headYaw=r->y;bodyYaw=r->y;}}
    updateFake();GaxUpdateKeys(player);
    auto origin=GaxPos(player);const float radius=range.load();
    struct Candidate{Actor* actor;float dist;};std::vector<Candidate> candidates;
    // Distance to the closest face of the hitbox (not to the feet): it is what
    // reach and acquisition are actually bounded by.
    auto add=[&](Actor* a){if(!a || !GaxValid(a))return;const GaxBox& b=GaxAABB(a);float d=GaxClosestDistSq(origin,b);
        if(std::isfinite(d)&&d<=radius*radius)candidates.push_back({a,d});};
    auto* manager=level->getGameplayUserManager();
    if(manager)manager->forEachActivePlayer([&](Player& other){
        if(&other==player || !GaxValid(&other))return true;
        const auto& name=other.getName();
        if(std::find(friendList.begin(),friendList.end(),name)!=friendList.end() || std::find(botList.begin(),botList.end(),name)!=botList.end())return true;
        if(!FakePlayerIsNpc(&other) && (other.getHealth()<=0 || !other.isAttackableGamemode()))return true;
        if(antiBot && !FakePlayerIsNpc(&other)) {auto* box=other.getAABBDim();if(!box || name.size()<2 || other.getNameTag().size()<2 || box->y<.05f || box->x<.05f || box->y>2.1f || box->x>10.9f)return true;}
        add(&other);return true;
    },true);
    bool fakeAllowed=std::find(friendList.begin(),friendList.end(),std::string("EClientBot"))==friendList.end() && std::find(botList.begin(),botList.end(),std::string("EClientBot"))==botList.end();
    if(fakeAllowed && npcActor && std::none_of(candidates.begin(),candidates.end(),[](const Candidate& c){return c.actor==npcActor;}))add(npcActor);
    if(fakeAllowed && fakeActor())add(fakeActor());
    bool targetMobs=mobs.load();
#ifdef ECLIENT_COMBAT_LAB
    if(eclient_gatyo::cpvpActive() && eclient_gatyo::cpvpMobs.load())targetMobs=true;
#endif
    if(targetMobs)for(Mob* mob:actors) {
        if(!mob || mob==player)continue;
        int type=mob->getEntityTypeId();
        // MobDetected's default accepts type 71; crystals are never aura targets.
        if(type==71 || type==319 || !MobDetected(type))continue;
        if(mob->getHealth()>0)add(mob);
    }
    std::sort(candidates.begin(),candidates.end(),[](const Candidate& a,const Candidate& b){return a.dist<b.dist;});
    if(candidates.empty()){
#ifdef ECLIENT_COMBAT_LAB
        if(eclient_gatyo::cpvpActive())eclient_gatyo::cpvpTrack(0,{});
#endif
        publish(false);tickCount=0;return;
    }
#ifdef ECLIENT_COMBAT_LAB
    bool cpvpEnabled=eclient_gatyo::cpvpActive();
    if(cpvpEnabled){Actor* tracked=candidates.front().actor;auto target=GaxPos(tracked);auto box=GaxAABB(tracked);eclient_gatyo::cpvpTrack(reinterpret_cast<std::uintptr_t>(tracked),{target.x,box.lower.y+1.62f,target.z});
        if(!eclient_gatyo::cpvpNeedsHit()){publish(false);tickCount=0;return;}}
#else
    constexpr bool cpvpEnabled=false;
#endif
    if(++tickCount<std::max(1,interval.load()))return;
    g_gaxTickSerial++;
    int mode=std::clamp(rotationMode.load(),0,GAX_ROT_COUNT-1);
    // Single-target mode picks the candidate closest to your look (not to your
    // feet): the one the crosshair is actually on.
    if(targetMode.load()==0 && candidates.size()>1 && mode!=GAX_ROT_NONE){
        if(vec2_t* cam=player->getRotation()){
            size_t best=0;float bestA=1.0e9f;
            for(size_t i=0;i<candidates.size();i++){float a=GaxViewAngleTo(player,candidates[i].actor,cam->y,cam->x);if(a<bestA){bestA=a;best=i;}}
            if(best!=0)std::swap(candidates[0],candidates[best]);
        }
    }
    Actor* target=candidates.front().actor;GaxV3 aim=GaxPos(target);aim.y+=.3f;
    float dx=aim.x-origin.x,dy=aim.y-origin.y,dz=aim.z-origin.z,dist=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(mode==GAX_ROT_HVHGOD)mode=GaxHvhStep(target,player);
    // Rotation lock radius: past it the aura stops turning the player at all,
    // so the crosshair cannot drift off after a target that has escaped.
    const float rotRadius=std::min(rotRange.load(),radius);
    const float lockDist=std::sqrt(candidates.front().dist);
    const bool rotate=lockDist<=rotRadius;
    float basePitch=rotation.x, baseYaw=rotation.y;
    if(rotate && mode!=GAX_ROT_NONE && mode!=GAX_ROT_STRAFE && dist>.001f){rotation={GaxWrap90(std::asin(std::clamp(dy/dist,-1.f,1.f))*-kGaxRad2Deg),GaxWrap180(-std::atan2(dx,dz)*kGaxRad2Deg)};headYaw=rotation.y;bodyYaw=rotation.y;basePitch=rotation.x;baseYaw=rotation.y;}
    GaxRotCtx ctx={50.f,.9f,8.f,1.f,3.f,.7f,1.5f,.1f,.1f,8,20,false,&rotation,&headYaw,1.f,
                   predictLead.load(),predictSpeed.load(),0.05f,25.0f,predictSmooth.load(),
                   predictBlend.load(),backshot.load(),rotScale.load(),aimSpot.load(),rotSpeed.load(),
                   hf2Smooth.load(),hf2Speed.load(),hf2Delay.load(),
                   hf3Smooth.load(),hf3Speed.load(),hf3Delay.load(),
                   hf4Smooth.load(),hf4Speed.load(),hf4Delay.load(),
                   radius,&bodyYaw};
    if(rotate){
    switch(mode){
    case GAX_ROT_SMOOTH:GaxSmooth(ctx,target,player);break;case GAX_ROT_NEMESIS:GaxNemesis(ctx,target,player);break;
    case GAX_ROT_VORTEX:GaxVortex(ctx,target,player);break;case GAX_ROT_FRONTSTRAFE:GaxFrontStrafe(ctx,target,player);break;
    case GAX_ROT_AIRHVH:GaxAirHvHPro(ctx,target,player);break;case GAX_ROT_ATOMIC:GaxAtomic(ctx,target,player);break;
    case GAX_ROT_ALPHA:GaxAlpha(ctx,target,player);break;case GAX_ROT_SCORE:GaxScore(ctx,target,player);break;
    case GAX_ROT_LEGION:GaxLegion(ctx,target,player);break;case GAX_ROT_VALHALLA:GaxValhalla(ctx,target,player);break;
    case GAX_ROT_BERSERK:GaxBerserk(ctx,target,player);break;case GAX_ROT_RAGNAROK:GaxRagnarok(ctx,target,player);break;
    case GAX_ROT_FENRIR:GaxFenrir(ctx,target,player);break;case GAX_ROT_ECLIPSE:GaxEclipse(ctx,target,player);break;
    case GAX_ROT_PREDICT:GaxPredict(ctx,target,player);break;case GAX_ROT_PREDICT_EDGE:GaxPredictEdge(ctx,target,player);break;
    case GAX_ROT_SNAP:GaxSnap(ctx,target,player);break;case GAX_ROT_CLOSEST:GaxClosest(ctx,target,player);break;
    case GAX_ROT_FRONTSX:GaxFrontsX(ctx,target,player);break;case GAX_ROT_ASTRAL:GaxAstral(ctx,target,player);break;
    case GAX_ROT_HUNTER:GaxHunter(ctx,target,player);break;case GAX_ROT_CLOUD:GaxCloud(ctx,target,player);break;
    case GAX_ROT_HEADFIRST:GaxHeadFirst(ctx,target,player);break;case GAX_ROT_HEADFIRST_V2:GaxHeadFirstV2(ctx,target,player);break;
    case GAX_ROT_HEADFIRST_V3:GaxHeadFirstV3(ctx,target,player);break;case GAX_ROT_HEADFIRST_V4:GaxHeadFirstV4(ctx,target,player);break;
    default:break;}
    // Prediction is a layer, not a mode: blend it over whatever the active
    // rotation produced. Strafe (like Gatyo's source) and None keep their
    // rotation untouched.
    if(mode!=GAX_ROT_NONE && mode!=GAX_ROT_STRAFE){GaxPredictBlend(ctx,target,player);GaxAimSpotLayer(ctx,target,player);}
    }
    // A NaN in the rotation reaches the camera and the packet: fall back to
    // the base rotation for this tick.
    if(!std::isfinite(rotation.x)||!std::isfinite(rotation.y)||!std::isfinite(headYaw)||!std::isfinite(bodyYaw)){rotation={basePitch,baseYaw};headYaw=baseYaw;bodyYaw=baseYaw;}
    bool valid=std::isfinite(rotation.x)&&std::isfinite(rotation.y)&&std::isfinite(headYaw);
    publish(rotate && valid && mode!=GAX_ROT_NONE && mode!=GAX_ROT_STRAFE);
    const float reachDist=reach.load();
    const float reachSq=reachDist*reachDist;
    int n=(!cpvpEnabled && targetMode.load())?int(candidates.size()):1;
    // One swingable predicate for both the weapon switch and the loop:
    // in reach, not hurt-immune, and actually facing it. Swinging at a target
    // the look is not on flags and hands the opponent a punish.
    auto swingable=[&](int i){Actor* actor=candidates[i].actor;
        if(candidates[i].dist>reachSq)return false;  // closest-face distance is squared
        if(hurtCheck.load() && !GaxIsFake(actor) && !FakePlayerIsNpc(actor) && static_cast<Mob*>(actor)->getHurtTime()>8)return false;
        if(mode!=GAX_ROT_NONE && GaxViewAngleTo(player,actor,rotation.y,rotation.x)>kGaxHitAngleDeg)return false;
        return true;};
    bool willSwing=false;for(int i=0;i<n;i++)if(swingable(i)){willSwing=true;break;}
    int switchRestore=-1;
    int sm=switchMode.load();
    if(willSwing && sm!=0) switchRestore=GaxSwitchWeapon(player,ci,sm);
    for(int i=0;i<n;i++){Actor* actor=candidates[i].actor;
        if(!swingable(i))continue;
        for(int k=0;k<(cpvpEnabled?1:multiplier.load());k++){
            if(randomizeHit.load() && std::rand()%100+1>hitChance.load())continue;
#ifdef ECLIENT_COMBAT_LAB
            // Capture before attacking: an attack can kill/despawn the actor.
            GaxV3 hitPos{};std::uintptr_t hitKey=0;
            if(cpvpEnabled){auto p=GaxPos(actor);auto box=GaxAABB(actor);hitPos={p.x,box.lower.y+1.62f,p.z};hitKey=reinterpret_cast<std::uintptr_t>(actor);}
#endif
            if(swingEnabled.load())player->swing();
            if(GaxIsFake(actor)) {
#ifdef ECLIENT_COMBAT_LAB
                eclient_fake::auraHit(player);
#endif
            } else game->attack(actor,true);
#ifdef ECLIENT_COMBAT_LAB
            if(cpvpEnabled)eclient_gatyo::cpvpHit(hitKey,{hitPos.x,hitPos.y,hitPos.z});
#endif
        }
    }
    if(switchRestore>=0)GaxSwitchRestore(player,ci,switchRestore);
    tickCount=0;
}
static void applyLocal(LocalPlayer* player){
    auto p=current();if(!p.active || !player)return;
    if(moveCamera.load()){player->setRotationX(p.pitch);player->setRotationY(p.yaw);}
    player->setYHeadRot(p.head);player->setYBodyRotation(bodyYaw);
}
static void applyPacket(void* packet){
    auto p=current();if(!p.active || !packet)return;
    std::memcpy(reinterpret_cast<char*>(packet)+0x2c,&p.pitch,4);
    std::memcpy(reinterpret_cast<char*>(packet)+0x30,&p.yaw,4);
    std::memcpy(reinterpret_cast<char*>(packet)+0x40,&p.head,4);
}
static void ui(){
    bool b=enabled.load();if(ImGui::Checkbox("Gatyo KillAura",&b))enabled.store(b);
    int mode=rotationMode.load();if(ImGui::Combo("Rotation mode",&mode,kGaxRotNames,GAX_ROT_COUNT))rotationMode.store(mode);
    float pl=predictLead.load();if(ImGui::SliderFloat("Predict distance##gax",&pl,0.f,0.5f,"%.3f"))predictLead.store(pl);
    float ps=predictSpeed.load();if(ImGui::SliderFloat("Predict speed##gax",&ps,0.f,2.f,"%.2f"))predictSpeed.store(ps);
    float pm=predictSmooth.load();if(ImGui::SliderFloat("Predict smoothing##gax",&pm,0.1f,1.f,"%.2f"))predictSmooth.store(pm);
    float pb=predictBlend.load();if(ImGui::SliderFloat("Predict amount##gax",&pb,0.f,1.f,"%.2f"))predictBlend.store(pb);
    float bs=backshot.load();if(ImGui::SliderFloat("Backshot##gax",&bs,0.f,2.f,"%.2f"))backshot.store(bs);
    float r=range.load();if(ImGui::SliderFloat("Range##gax",&r,1.f,32.f,"%.1f blocks"))range.store(r);
    float rr=rotRange.load();if(ImGui::SliderFloat("Rot range##gax",&rr,0.f,32.f,"%.1f blocks"))rotRange.store(rr);
    float rh=reach.load();if(ImGui::SliderFloat("Reach##gax",&rh,1.f,6.f,"%.2f blocks"))reach.store(rh);
    float rs=rotScale.load();if(ImGui::SliderFloat("Orbit size##gax",&rs,0.25f,4.0f,"%.2fx"))rotScale.store(rs);
    float rspeed=rotSpeed.load();if(ImGui::SliderFloat("Rotation speed##gax",&rspeed,0.25f,4.0f,"%.2fx"))rotSpeed.store(rspeed);
    int as=aimSpot.load();if(ImGui::Combo("Aim spot##gax",&as,kGaxAimSpotNames,kGaxAimSpotCount))aimSpot.store(as);
    bool rnd=randomizeHit.load();if(ImGui::Checkbox("Randomize hit##gax",&rnd))randomizeHit.store(rnd);
    int hc=hitChance.load();if(ImGui::SliderInt("Hit chance",&hc,1,100))hitChance.store(hc);
    int sm=switchMode.load();const char* switchModes[]={"Off","Full (keep best)","Silent (swap on hit)"};if(ImGui::Combo("Switch weapon",&sm,switchModes,3))switchMode.store(sm);
    int n=interval.load();if(ImGui::SliderInt("Attack interval (ticks)",&n,1,40))interval.store(n);
    n=multiplier.load();if(ImGui::SliderInt("Hits per attack",&n,1,5))multiplier.store(n);
    int m=targetMode.load();const char* targets[]={"Nearest","Multiple"};if(ImGui::Combo("Targets",&m,targets,2))targetMode.store(m);
    b=moveCamera.load();if(ImGui::Checkbox("Move camera / target lock",&b))moveCamera.store(b);
    b=swingEnabled.load();if(ImGui::Checkbox("Swing##gax",&b))swingEnabled.store(b);
    b=hurtCheck.load();if(ImGui::Checkbox("Hurt check##gax",&b))hurtCheck.store(b);
    b=mobs.load();if(ImGui::Checkbox("Attack mobs##gax",&b))mobs.store(b);
    float h2s=hf2Smooth.load();if(ImGui::SliderFloat("HeadFirst V2 smoothing",&h2s,0.05f,0.95f,"%.2f"))hf2Smooth.store(h2s);
    float h2c=hf2Speed.load();if(ImGui::SliderFloat("HeadFirst V2 speed (deg/tick)",&h2c,1.f,45.f,"%.1f"))hf2Speed.store(h2c);
    float h2d=hf2Delay.load();if(ImGui::SliderFloat("HeadFirst V2 body delay (ticks)",&h2d,0.f,10.f,"%.0f"))hf2Delay.store(h2d);
    float h3s=hf3Smooth.load();if(ImGui::SliderFloat("HeadFirst V3 smoothing",&h3s,0.05f,0.95f,"%.2f"))hf3Smooth.store(h3s);
    float h3c=hf3Speed.load();if(ImGui::SliderFloat("HeadFirst V3 speed (deg/tick)",&h3c,1.f,45.f,"%.1f"))hf3Speed.store(h3c);
    float h3d=hf3Delay.load();if(ImGui::SliderFloat("HeadFirst V3 body delay (ticks)",&h3d,0.f,10.f,"%.0f"))hf3Delay.store(h3d);
    float h4s=hf4Smooth.load();if(ImGui::SliderFloat("HeadFirst V4 smoothing",&h4s,0.05f,0.95f,"%.2f"))hf4Smooth.store(h4s);
    float h4c=hf4Speed.load();if(ImGui::SliderFloat("HeadFirst V4 speed (deg/tick)",&h4c,1.f,45.f,"%.1f"))hf4Speed.store(h4c);
    float h4d=hf4Delay.load();if(ImGui::SliderFloat("HeadFirst V4 body delay (ticks)",&h4d,0.f,10.f,"%.0f"))hf4Delay.store(h4d);
    ImGui::TextWrapped("Range acquires targets, Rot range is how far the rotations still lock on, Reach is how far a swing is thrown. Bedrock's entity interaction range is about 2.9 blocks in survival (5.6 in creative), so Reach defaults to 3.0: past it a swing is a whiff that only hands the opponent a punish. Orbit size scales how wide every rotation's aim sweeps around the target (1.0x is the original, it never changes the rotation speed); combine a big Orbit size with a big Rot range to spin from further away. Aim spot picks which body part to hit: Reach aims at the part of the hitbox nearest your eye level, which is how reach is actually measured, so it wastes the least. Use this instead of the original KillAura. Strafe, like Gatyo's source, does not apply packet rotations. Modes may flag or be rejected.");
}
}
