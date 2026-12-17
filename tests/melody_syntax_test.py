"""Syntax test for the Melody special edition headers.

The Melody port headers only compile inside the Apollon main.cpp translation
unit (the tree's headers have no include guards). This test reproduces that
environment on the host without the NDK: it extracts the pinned archive, uses
the real Vector.h and real ImGui headers from it, declares faithful minimal
stand-ins for the single-TU tree API the port touches (signatures mirror
hook_classes.h / hook_utils.h / variables.h), and runs g++ -fsyntax-only over
the melody headers with the same warning flags as the build (-Wall -Werror).

The real NDK build in CI remains the authoritative check; this test catches
type and signature drift earlier.
"""
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
archive = root / 'Apollon_Client_ImGui_v4.62_1.21.111 (3).zip'
prefix = 'Apollon_Client_ImGui/app/src/main/jni/'

HARNESS = r'''
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <cstring>
#include <cmath>

// Real vector types from the pinned archive (the test driver sanitizes the
// clang-only "const struct" declarations and libc++-only std::asinf/std::atan2f
// spellings; the types and methods stay verbatim).
#include "Vector.h"

// Real ImGui signatures for the Melody menu page.
#include "ImGui/imgui.h"

// Faithful minimal stand-ins for the single-TU tree API the port touches.
// Signatures mirror hook_classes.h, hook_utils.h and variables.h.
static bool panic = false, inMenu = true, antiBot = true;
static std::vector<std::string> friendList, botList;
static bool MobDetected(int actorId) { (void)actorId; return true; }

class Actor;
class GameMode {
public:
    void attack(Actor* obj, bool a2) { (void)obj; (void)a2; }
};
class BlockSource {};
class Player;
class GameplayUserManager {
public:
    void forEachActivePlayer(std::function<bool(Player&)> func, bool a3) { (void)func; (void)a3; }
};
class Level {
public:
    GameplayUserManager* getGameplayUserManager() { return nullptr; }
};
class Actor {
public:
    vec3_t* getPosition() { return nullptr; }
    Level* getLevel() { return nullptr; }
    int getEntityTypeId() { return 0; }
    int getHealth() { return 0; }
    bool isAttackableGamemode() { return false; }
    const std::string& getNameTag() { static const std::string s; return s; }
    vec2_t* getAABBDim() { return nullptr; }
    BlockSource* getDimensionBlockSource() { return nullptr; }
};
class Mob : public Actor {
public:
    int getHurtTime() { return 0; }
};
class Player : public Mob {
public:
    GameMode* getGameMode() { return nullptr; }
    const std::string& getName() { static const std::string s; return s; }
};
class LocalPlayer : public Player {
public:
    void swing() {}
};

namespace eclient_bypass_fly {
struct FlyInput { bool moving; float dirX, dirZ; bool up, down; };
static bool gatoFly = false, flyLookControl = true, flyAntiKick = true;
static std::atomic<bool> bypassFly{false};
static FlyInput FlyReadInput(LocalPlayer* player) { (void)player; return {}; }
static vec3_t* FlyVelocity(Actor* actor) { (void)actor; return nullptr; }
}
namespace eclient_gatyo_aura { static std::atomic<bool> enabled{false}; }
namespace eclient_fly2_adapter { static std::atomic<bool> enabled{false}; }
#ifdef ECLIENT_COMBAT_LAB
namespace eclient_autouse { static bool busy() { return false; } }
namespace eclient_gatyo { static bool cpvpActive() { return false; } }
#endif

// The Melody port, in main.cpp include order.
#include "melody_module.h"
#include "melody_sdk.h"
#include "melody_killaura.h"
#include "melody_fly.h"
#include "melody_integration.h"

int main() {
    // Instantiate the dispatch surface so signatures are fully checked.
    (void)eclient_melody::killaura;
    (void)eclient_melody::fly;
    (void)melody::getPlayerInventory(nullptr);
    return 0;
}
'''

with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.startswith(prefix):
                z.extract(name, tmp)
    jni = Path(tmp) / prefix
    # Sanitize the two clang/libc++ dialect spellings in Vector.h that host
    # g++ rejects (the NDK's clang accepts them; the types stay verbatim).
    vector = (jni / 'Vector.h').read_text()
    vector = vector.replace('const struct vec', 'struct vec')
    vector = vector.replace('std::asinf', 'asinf').replace('std::atan2f', 'atan2f')
    (jni / 'Vector.h').write_text(vector)
    harness = Path(tmp) / 'melody_syntax_harness.cpp'
    harness.write_text(HARNESS)
    # Same effective warning surface as the NDK build (Android.mk uses clang's
    # -Wno-error=c++11-narrowing spelling; the host g++ spelling is -Wno-narrowing).
    # The melody headers resolve from the repository (the overlay copies them
    # verbatim into the jni tree). -Wno-deprecated-copy silences a Vector.h
    # warning that the tree's own code base also triggers.
    flags = ['-std=c++17', '-fsyntax-only', '-Wall', '-Wextra', '-Werror',
             '-Wno-narrowing', '-Wno-deprecated-copy', '-fpermissive',
             f'-I{jni}', f'-I{root / "apollon-adapter" / "melody"}']
    for extra in ([], ['-DECLIENT_COMBAT_LAB=1']):
        result = subprocess.run(['g++', *flags, *extra, str(harness)],
                                capture_output=True, text=True)
        if result.returncode != 0:
            label = 'combat-lab' if extra else 'plain'
            sys.stderr.write(f'Melody syntax check failed ({label} variant):\n{result.stderr}\n')
            sys.exit(1)

print('Melody special-edition syntax test passed (real Vector.h, real ImGui, both variants)')
