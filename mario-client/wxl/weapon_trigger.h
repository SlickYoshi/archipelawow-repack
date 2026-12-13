#pragma once
#include <cstdint>
namespace mario_test {
// Mirrors MarioGearPolicy.h and build_mario_gear.py from v0.4.0.
// Slot index 14 is the main-hand Fists (WoW inventory slot 16).
constexpr bool isMarioWeapon(uint32_t id) {return id>=910000u && id<914032u && (id-910000u)%16u==14u;}
struct WeaponTrigger {
 bool known=false, equipped=false, pending=false;
 void reset(){known=false;equipped=false;pending=false;}
 void observe(uint32_t id){bool next=isMarioWeapon(id); if(!known || next!=equipped){pending=next||known;equipped=next;known=true;}}
 // A gear edge takes precedence over a simultaneous manual toggle. No repeated retries
 // after failed initialization; the manual toggle remains available for diagnosis.
 bool desired(bool manual,bool active,bool& action){action=pending||manual;bool result=pending?equipped:(manual?!active:active);pending=false;return result;}
};
}
