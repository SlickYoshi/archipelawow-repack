// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mario_bridge.h"
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace mario_model {
constexpr unsigned version=800;
constexpr float scale=.65f;
// Only the two world-scene element queue call sites of the pinned WXL M2.IsDrawable seam.
constexpr bool worldQueue(uintptr_t ret){return ret==0x00821C77u||ret==0x00822AB5u;}
inline bool finite(MBVec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
// D3D row-vector transform: remove native simulation root, scale and rotate, then
// put it at the authoritative WoW player's location. Camera is deliberately absent.
inline bool anchor(MBVec3 root,float rootYaw,MBVec3 player,float playerYaw,float s,float* m){
 if(!m||!finite(root)||!finite(player)||!std::isfinite(rootYaw)||!std::isfinite(playerYaw)||!std::isfinite(s)||s<=0)return false;
 float a=playerYaw-rootYaw,c=std::cos(a)*s,b=std::sin(a)*s;
 float out[16]={c,b,0,0,-b,c,0,0,0,0,s,0,player.x-root.x*c+root.y*b,player.y-root.x*b-root.y*c,player.z-root.z*s,1};
 std::copy(out,out+16,m);return true;
}
// Camera aim point for the local model: preserve the native orbit eye and zoom, but
// target the middle of Mario instead of a point above his visible body. Reject stale,
// first-person, invalid or distant/non-player cameras in the caller or here.
inline bool cameraAim(MBVec3 eye,MBVec3 nativeTarget,MBVec3 player,MBVec3& target){
 if(!finite(eye)||!finite(nativeTarget)||!finite(player))return false;
 MBVec3 center{player.x,player.y,player.z+1.0f};
 float dx=eye.x-center.x,dy=eye.y-center.y,dz=eye.z-center.z;
 float distance=std::hypot(std::hypot(dx,dy),dz);
 float targetOffset=std::hypot(std::hypot(nativeTarget.x-player.x,nativeTarget.y-player.y),nativeTarget.z-player.z);
 if(distance<1.5f||distance>100.f||targetOffset>8.f)return false;
 target=center;return true;
}
struct Motion {
 MBVec3 prev{}; bool have=false; float speed=0,heading=0;
 void reset(){*this={};}
 MBInput sample(MBVec3 p,float yaw,float dt,bool airborne){MBInput in{};in.camera_yaw=yaw;
  if(!finite(p)||!std::isfinite(yaw)||!std::isfinite(dt)||dt<=0||dt>.25f){reset();return in;}
  if(!have){prev=p;heading=yaw;have=true;return in;}
  float dx=p.x-prev.x,dy=p.y-prev.y,dz=p.z-prev.z;prev=p;float dist=std::hypot(dx,dy);
  if(dist>4.f||std::abs(dz)>4.f){speed=0;heading=yaw;return in;}
  float instant=dist/dt;if(instant>.10f)heading=std::atan2(dy,dx);
  speed+=(std::clamp(instant,0.f,12.f)-speed)*std::min(1.f,dt*14.f);
  if(speed>.18f){in.camera_yaw=heading;in.stick_y=std::clamp(speed/7.f,.18f,1.f);}
  in.jump=airborne&&dz>.005f;return in;
 }
};
}
