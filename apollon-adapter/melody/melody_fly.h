#pragma once
// Melody Fly, ported for the E-Client special edition.
//
// Source: Melody PC client (Client/ModuleManager/Modules/Movement/Fly.cpp/.h).
// Kept from Melody: the StateVector velocity write each normal tick, the
// Speed ("X-Axis") and Speedy ("Y-Axis") magnitudes (Speedy was a file global
// on PC; it lives on the module here), and the hover behavior (no input ->
// zero horizontal velocity; neither up nor down -> zero vertical velocity).
// Adapted (mobile):
//   - Melody derived direction from WASD keys and player yaw (its getMotion
//     key math). The touch joystick already expresses that intent in world
//     space, so the direction comes from eclient_bypass_fly::FlyReadInput —
//     the same reader the tree's own fly modules use.
//   - VK_SPACE / VK_SHIFT map to the fly Up/Down intents from the same reader
//     (jump button, descend button, look-pitch fallback — FlyReadInput's
//     existing resolution).
//   - The velocity write uses FlyVelocity (StateVector + 24), the facility
//     this tree's fly modules already write through.
//
// FALLBACK: this module stands down while Gatyo Fly (gatoFly/bypassFly) or
// Fly2 is enabled — the proven flight modules keep priority. The Melody menu
// page carries a Gatyo Fly fallback toggle for the same reason.
//
// Caveats inherited from this tree: velocity writes can trigger server
// corrections (Anti Knockback interplay), and the write happens before the
// game's original tick so the movement systems consume it the same way they
// consume the tree's other fly modules.
//
// INCLUDED FROM main.cpp ONLY, after hook_classes.h / variables.h.

#include "melody_module.h"
#include "melody_sdk.h"

namespace melody {

class Fly : public Module {
public:
    float Speed = 4.f;    // Melody's "X-Axis" slider
    float Speedy = 5.0f;  // Melody's "Y-Axis" slider

    Fly() : Module("Melody Fly", "Melody PC port: velocity flight (experimental).", Category::MOVEMENT) {
        addSlider<float>("X-Axis", "Horizontal flight speed", ValueType::FLOAT_T, &Speed, 0.f, 20.f);
        addSlider<float>("Y-Axis", "Vertical flight speed", ValueType::FLOAT_T, &Speedy, 0.f, 20.f);
    }

    void onNormalTick(void* actor) override {
        auto* localPlayer = static_cast<LocalPlayer*>(actor);
        if (!localPlayer) return;

        const MoveInput input = melody::getMoveInput();

        // Melody: motion = getMotion(yaw, Speed); velocity.x = motion.x;
        // velocity.z = motion.y; on mobile the joystick already gives the
        // world-space direction, so the key->yaw conversion is not needed.
        float vx = 0.f, vz = 0.f;
        if (input.moving) {
            vx = input.dirX * Speed / 10.0f;
            vz = input.dirZ * Speed / 10.0f;
        }

        // Melody: VK_SPACE -> +Speedy/10, VK_SHIFT -> -Speedy/10, else 0.
        float vy = 0.f;
        if (input.up) vy = Speedy / 10.0f;
        else if (input.down) vy = -Speedy / 10.0f;

        vec3_t* velocity = melody::getVelocity(localPlayer);
        if (!velocity) return;
        velocity->x = vx;
        velocity->z = vz;
        velocity->y = vy;
    }
};

} // namespace melody
