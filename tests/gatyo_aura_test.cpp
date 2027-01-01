#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
struct vec3_t{float x=0,y=0,z=0;};struct vec2_t{float x=0,y=0;};
struct Aabb {vec3_t lower,upper;vec2_t dims;};
// The AABB lives in world coordinates, like the game stores it: deriving it
// from state[0] here keeps it consistent with every teleport the test does.
struct Actor {vec3_t state[3]{};vec2_t rot{};Aabb box{{-.3f,0,-.3f},{.3f,1.8f,.3f},{.6f,1.8f}};int type=319;
    vec3_t* getPosition(){return state;}vec2_t* getRotation(){return &rot;}vec2_t* getAABBDim(){box.lower={state[0].x-.3f,state[0].y,state[0].z-.3f};box.upper={state[0].x+.3f,state[0].y+1.8f,state[0].z+.3f};return &box.dims;}int getEntityTypeId(){return type;}
    void setRotationX(float x){rot.x=x;}void setRotationY(float y){rot.y=y;}void setYHeadRot(float){}void setYBodyRotation(float){} };
struct Mob:Actor {int getHealth(){return 20;}int getHurtTime(){return 0;}};
struct Player:Mob {std::string name="enemy";const std::string& getName(){return name;}const std::string& getNameTag(){return name;}bool isAttackableGamemode(){return true;}};
struct LocalPlayer:Player {void swing(){}};
struct GameplayUserManager {Player* p=nullptr;void forEachActivePlayer(std::function<bool(Player&)> f,bool){if(p)f(*p);}};
struct BlockSource;  // only the pointer type is used in the aura's signature; methods are aarch64-only
struct Level {GameplayUserManager manager;GameplayUserManager* getGameplayUserManager(){return &manager;}};
int attackCount=0;struct GameMode {int hits=0;Actor* last=nullptr;void attack(Actor* a,bool){++hits;last=a;++attackCount;}};
namespace Fields64 {constexpr int GetPosition=0x208,ActorRotation=0x218;}
namespace astral_bypass_fly {float g_moveInputX=0,g_moveInputZ=0,g_moveDeadzone=.0006f;}
bool panic=false,inMenu=false,antiBot=false;std::vector<std::string> friendList,botList;
bool MobDetected(int){return true;}
template<class T>T ImClamp(T v,T a,T b){return std::clamp(v,a,b);}
enum ImGuiColorEditFlags_{ImGuiColorEditFlags_NoInputs=1<<6};
enum ImGuiCol_{ImGuiCol_Text, ImGuiCol_TextDisabled};
struct ImVec4 {float x=0,y=0,z=0,w=0;};
namespace ImGui {bool Checkbox(const char*,bool*){return false;}bool Combo(const char*,int*,const char* const[],int){return false;}bool SliderFloat(const char*,float*,float,float,const char*){return false;}bool SliderInt(const char*,int*,int,int){return false;}bool ColorEdit4(const char*,float*,int){return false;}void TextWrapped(const char*,...){}}
namespace ImGui {ImVec4 GetStyleColorVec4(int){return {};}void PushStyleColor(int,const ImVec4&){}void PopStyleColor(int=1){}void SetWindowFontScale(float){}}
#ifdef ASTRAL_COMBAT_LAB
namespace astral_fake_sim {struct Vec {float x=0,y=0,z=0;};struct State {Vec feet{},velocity{};float pitch=0,yaw=0;};}
namespace astral_fake {bool auraSnapshot(astral_fake_sim::State&,bool&,Actor*&){return false;}void auraHit(LocalPlayer*){++attackCount;}}
namespace astral_gatyo {
    std::atomic<bool> cpvpMobs{false};bool active=false,needsHit=true;std::uintptr_t tracked=0,hit=0;vec3_t trackedPos{};int attacksAtHit=0;
    bool cpvpActive(){return active;}bool cpvpNeedsHit(){return active && needsHit;}
    void cpvpTrack(std::uintptr_t key,const vec3_t& pos){tracked=key;trackedPos=pos;}
    void cpvpHit(std::uintptr_t key,const vec3_t&){hit=key;attacksAtHit=attackCount;needsHit=false;}
}
#endif
#include "../astral-adapter/gatyo-aura/gatyo_aura.h"
int main(){
    using namespace astral_gatyo_aura;
    LocalPlayer player;Player target;target.state[0]={2,0,1};Level level;level.manager.p=&target;GameMode gm;std::vector<Mob*> actors;
    tick(&player,&level,&gm,actors);assert(gm.hits==0);enabled=true;range=4;
    for(int i=0;i<GAX_ROT_COUNT;i++){rotationMode=i;for(int j=0;j<5;j++)tick(&player,&level,&gm,actors);auto p=current();
        if(i==GAX_ROT_NONE || i==GAX_ROT_STRAFE)assert(!p.active);else {assert(p.active);assert(std::isfinite(p.pitch)&&std::isfinite(p.yaw));}}
    assert(gm.hits==GAX_ROT_COUNT*5);char packet[256]{};applyPacket(packet);float yaw;std::memcpy(&yaw,packet+0x30,4);assert(std::isfinite(yaw));applyLocal(&player);
#ifdef ASTRAL_COMBAT_LAB
    reset();level.manager.p=nullptr;Mob mob;mob.type=4875;mob.state[0]={2,-1.25f,1};
    Mob crystal;crystal.type=71;crystal.state[0]={.5f,0,0};actors={&mob,&crystal};
    astral_gatyo::active=true;astral_gatyo::needsHit=true;astral_gatyo::cpvpMobs=false;mobs=false;interval=3;rotationMode=GAX_ROT_NONE;
    int before=gm.hits;tick(&player,&level,&gm,actors);assert(gm.hits==before && astral_gatyo::tracked==0);
    astral_gatyo::cpvpMobs=true;tick(&player,&level,&gm,actors);tick(&player,&level,&gm,actors);assert(gm.hits==before);
    tick(&player,&level,&gm,actors);assert(gm.hits==before+1 && gm.last==&mob);
    assert(astral_gatyo::hit==reinterpret_cast<std::uintptr_t>(&mob) && astral_gatyo::attacksAtHit==attackCount);
    assert(std::abs(astral_gatyo::trackedPos.y-(-1.25f+1.62f))<.0001f);
    for(int i=0;i<10;++i){tick(&player,&level,&gm,actors);}assert(gm.hits==before+1);
    astral_gatyo::needsHit=true;tick(&player,&level,&gm,actors);tick(&player,&level,&gm,actors);assert(gm.hits==before+1);
    tick(&player,&level,&gm,actors);assert(gm.hits==before+2 && gm.last==&mob);
    astral_gatyo::active=false;astral_gatyo::cpvpMobs=false;actors.clear();interval=1;level.manager.p=&target;
#endif
    // Prediction is a layer over any rotation, and the backshot term only acts
    // on a target that is actually retreating.
    target.state[0]={2,0,1};target.name="enemy";
    predictLead=0.15f;predictSpeed=0.f;predictSmooth=1.f;range=8;rotationMode=GAX_ROT_SMOOTH;
    auto yawAfter=[&](int ticks){for(int i=0;i<ticks;i++)tick(&player,&level,&gm,actors);return current().yaw;};
    // reset() before each run so the velocity filter starts from the same state.
    reset();target.state[2]={1.f,0,0};predictBlend=0.f;backshot=0.f;float modeOnly=yawAfter(8);
    reset();target.state[2]={1.f,0,0};predictBlend=1.f;backshot=0.f;float blended=yawAfter(8);
    assert(std::isfinite(modeOnly)&&std::isfinite(blended));
    assert(std::abs(modeOnly-blended)>0.01f);
    reset();target.state[2]={1.f,0,0};predictBlend=1.f;backshot=0.f;float awayNo=yawAfter(8);
    reset();target.state[2]={1.f,0,0};predictBlend=1.f;backshot=2.f;float awayYes=yawAfter(8);
    assert(std::abs(awayNo-awayYes)>0.01f);
    reset();target.state[2]={-1.f,0,0};predictBlend=1.f;backshot=0.f;float nearNo=yawAfter(8);
    reset();target.state[2]={-1.f,0,0};predictBlend=1.f;backshot=2.f;float nearYes=yawAfter(8);
    assert(std::abs(nearNo-nearYes)<0.001f);
    assert(std::isfinite(nearYes));
    // FLORA: every profile keeps weights finite and inside [floor, 1].
    #include "../astral-adapter/gatyo-aura/flora_gatyo.h"
    {
        FloraMath::Params fp;
        for (int k = 0; k < 4; k++) {
            float w0 = FloraMath::WeightFloor((FloraMath::Kind)k);
            for (int e = 0; e <= 180; e += 3) {
                float w = FloraMath::Weight((FloraMath::Kind)k, (float)e, fp);
                assert(std::isfinite(w) && w >= w0 - 0.001f && w <= 1.0f);
            }
        }
        FloraMath::Params raw; raw.sunK = 999; raw.sunRho = -4.f; raw.mimS = 100.f; raw.orcM = 99;
        FloraMath::Params clean = FloraMath::Sanitize(raw);
        assert(clean.sunK >= 1 && clean.sunK <= 16 && clean.sunRho >= 0.01f && clean.sunRho <= 1.0f);
        assert(clean.mimS >= 0.05f && clean.mimS <= 5.0f && clean.orcM >= 1 && clean.orcM < clean.orcN);
    }
    // Range gates: past Rot range the aura stops locking, past Reach it stops swinging.
    interval=1;predictBlend=0.f;predictSpeed=0.f;predictLead=0.f;backshot=0.f;rotationMode=GAX_ROT_SMOOTH;
    reset();target.state[0]={20,0,0};target.state[2]={0,0,0};target.name="enemy";
    range=32.f;rotRange=6.f;reach=3.f;
    for(int i=0;i<4;i++)tick(&player,&level,&gm,actors);
    assert(!current().active);
    int hitsFar=gm.hits;
    reset();target.state[0]={2,0,0};
    for(int i=0;i<4;i++)tick(&player,&level,&gm,actors);
    assert(current().active);
    assert(gm.hits>hitsFar);
    // Inside rot range but outside real reach: it locks on and never swings.
    reset();target.state[0]={5,0,0};
    range=32.f;rotRange=12.f;reach=3.f;
    for(int i=0;i<4;i++)tick(&player,&level,&gm,actors);
    assert(current().active);
    int hitsBefore=gm.hits;
    for(int i=0;i<4;i++)tick(&player,&level,&gm,actors);
    assert(gm.hits==hitsBefore);
    // Back inside reach: it swings again.
    reset();target.state[0]={2,0,0};
    for(int i=0;i<4;i++)tick(&player,&level,&gm,actors);
    assert(gm.hits>hitsBefore);
    // Target boxes live at the world position of the target (the real client
    // stores the AABB in world coordinates too).
    auto placeBox=[&](){target.box.lower={target.state[0].x-.3f,target.state[0].y,target.state[0].z-.3f};target.box.upper={target.state[0].x+.3f,target.state[0].y+1.8f,target.state[0].z+.3f};};
    // Orbit size scales the aim offset of the current rotations, never their
    // angular speed: with Vanilla pitch the swept point differs by the size
    // factor, so the emitted rotation must move while staying finite.
    rotRange=12.f;reach=3.f;range=8.f;interval=1;rotationMode=GAX_ROT_VORTEX;
    predictBlend=0.f;predictSpeed=0.f;predictLead=0.f;backshot=0.f;aimSpot=1;
    reset();target.state[0]={2,0,0};target.state[2]={0,0,0};target.name="enemy";placeBox();
    rotScale=1.f;for(int i=0;i<3;i++)tick(&player,&level,&gm,actors);float yawSmall=current().yaw,pitchSmall=current().pitch;
    reset();target.state[0]={2,0,0};target.state[2]={0,0,0};placeBox();rotScale=2.5f;for(int i=0;i<3;i++)tick(&player,&level,&gm,actors);float yawBig=current().yaw,pitchBig=current().pitch;
    assert(std::isfinite(yawSmall)&&std::isfinite(pitchSmall)&&std::isfinite(yawBig)&&std::isfinite(pitchBig));
    assert(std::abs(yawSmall-yawBig)+std::abs(pitchSmall-pitchBig)>0.05f);
    rotScale=1.f;aimSpot=0;
    // Aim spot: Reach re-pitches the rotation onto the hitbox height nearest
    // the attacker's eye; Vanilla keeps the mode's pitch; Head and Feet differ.
    rotationMode=GAX_ROT_PREDICT;predictSmooth=1.f;
    aimSpot=1;reset();target.state[0]={2,0,0};target.state[2]={0,0,0};placeBox();for(int i=0;i<6;i++)tick(&player,&level,&gm,actors);float vanillaPitch=current().pitch;
    aimSpot=0;reset();target.state[0]={2,0,0};target.state[2]={0,0,0};placeBox();for(int i=0;i<6;i++)tick(&player,&level,&gm,actors);float reachPitch=current().pitch;
    assert(std::abs(vanillaPitch-reachPitch)>0.25f);
    assert(std::abs(reachPitch)<0.01f);
    aimSpot=2;reset();target.state[0]={2,0,0};target.state[2]={0,0,0};placeBox();for(int i=0;i<6;i++)tick(&player,&level,&gm,actors);float headPitch=current().pitch;
    aimSpot=3;reset();target.state[0]={2,0,0};target.state[2]={0,0,0};placeBox();for(int i=0;i<6;i++)tick(&player,&level,&gm,actors);float feetPitch=current().pitch;
    assert(headPitch<-15.f);
    assert(std::abs(feetPitch)<std::abs(headPitch));
    aimSpot=0;
    friendList.push_back("enemy");tick(&player,&level,&gm,actors);assert(!current().active);friendList.clear();ui();reset();assert(!current().active);
}
