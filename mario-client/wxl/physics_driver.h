// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mario_client.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace mario_physics {
constexpr float pi=3.14159265358979323846f;
inline float angle(float a){return std::remainder(a,2*pi);}
inline float cameraHeading(const float* view,float fallback){
 if(!view||!std::isfinite(view[2])||!std::isfinite(view[6])||std::hypot(view[2],view[6])<.05f)return fallback;
 return std::atan2(view[6],view[2]); // row-vector view's forward column
}
struct Intent {bool forward=false,left=false,right=false,jump=false; unsigned attack=0;};
// Real libsm64 supplies the direction and inertia; the adapter quantizes that to
// ordinary WoW movement controls. It never writes coordinates or changes speed limits.
struct Driver {
 bool armed=false, lastJump=false, wasSteering=false; float coast=0; uint32_t lastImpact=0; bool impactSeen=false;
 void reset(){*this={};}
 Intent step(const MCFrame& input,const MBUpdate& update,float facing,float dt,bool falling,bool allowed){
  Intent o{};
  if(!allowed||!input.active||!std::isfinite(facing)||!std::isfinite(dt)||dt<0||dt>.15f){reset();return o;}
  const float stick=std::hypot(input.motion.stick_x,input.motion.stick_y);
  if(!armed){if(stick>.12f||input.motion.jump||input.motion.attack||input.motion.crouch)return o;armed=true;}
  if(stick>.12f)coast=.18f;else coast=std::max(0.f,coast-dt);
  float vx=update.state.velocity.x,vy=update.state.velocity.y;
  float speed=std::hypot(vx,vy);
  if(std::isfinite(speed)&&(stick>.12f||coast>0)&&speed>.50f){
   float error=angle(std::atan2(vy,vx)-facing);
   float dead=wasSteering?.10f:.20f;
   o.left=error>dead;o.right=error< -dead;wasSteering=o.left||o.right;
   // Turn in place for large changes; do not walk backwards into hazards.
   o.forward=std::abs(error)<.65f;
  }else wasSteering=false;
  o.jump=input.motion.jump&&!lastJump&&!falling;lastJump=input.motion.jump!=0;
  // At most one fresh native attack event per update, no queued cooldown retries.
  // World target, spell and global cooldown validation are left to WoW/AzerothCore.
  for(unsigned i=0;i<std::min(update.event_count,MB_MAX_EVENTS);++i){auto& e=update.events[i];
   if(impactSeen&&e.tick<=lastImpact)continue;lastImpact=e.tick;impactSeen=true;
   if(!o.attack&&(e.kind==MB_PUNCH||e.kind==MB_KICK))o.attack=e.kind;
  }
  return o;
 }
};
inline bool isMeleeSpell(unsigned kind,unsigned spell){return kind==MB_PUNCH?(spell>=90000&&spell<=90006):kind==MB_KICK?(spell>=90010&&spell<=90016):false;}
}
