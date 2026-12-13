// SPDX-License-Identifier: GPL-2.0-or-later
#include "mario_client.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){MCFrame f{}; MBUpdate u{}; MCPad p{};p.connected=1;constexpr uint32_t ctx=15;auto map=[&](uint32_t c=15){assert(mc_map_input(p,c,1.f/30,0,&f)==0);};
 mc_reset_input();p.buttons=MC_A|MC_X;p.lt=100;map();assert(f.active&&!f.motion.jump&&!f.motion.crouch&&!f.actions);
 p.buttons=0;p.lt=0;map();p.buttons=MC_A|MC_X;p.lt=100;map();assert(f.motion.jump&&f.motion.crouch&&f.actions==MC_INTERACT);map();assert(!f.actions&&f.motion.jump);
 p.lx=5000;p.ly=0;map();assert(f.motion.stick_x==0);p.lx=32767;p.ly=32767;map();assert(std::abs(std::hypot(f.motion.stick_x,f.motion.stick_y)-1)<.001);p.lx=16000;p.ly=0;map();assert(f.motion.stick_x>.3&&f.motion.stick_x<.4);
 p.rx=32767;map();assert(f.yaw_delta<0&&f.motion.camera_yaw<0);p.rx=0;
 p.buttons=MC_B|MC_Y;map();assert(f.motion.attack&&(f.actions&MC_POWER));p.rt=50;map();assert(f.actions==MC_SECONDARY);map();assert(!f.actions);
 map(ctx|MC_MENU);assert(!f.active&&!f.motion.attack&&!f.actions);p.buttons=0;map(ctx|MC_MENU);p.buttons=MC_A|MC_DOWN;map(ctx|MC_MENU);assert(f.actions==(MC_CONFIRM|MC_ACTION_DOWN));map();assert(!f.motion.jump&&!f.actions);p.buttons=0;map();p.buttons=MC_A;map();assert(f.motion.jump);
 map(ctx&~MC_FOCUS);assert(!f.active&&!f.actions);map();assert(!f.motion.jump);p.connected=0;map();assert(!f.active&&!f.connected);p.connected=1;map();assert(!f.motion.jump);
 assert(mc_tick(p,0,.1f,0,&f,&u)==0&&!u.steps&&!u.event_count);assert(mc_tick(p,ctx,.1f,0,&f,&u)==MB_NOT_READY); // bridge not opened
 MCConfig bad{1,.2f,1,1,30,0,{}};assert(mc_configure(bad)==MB_INVALID);assert(mc_map_input(p,ctx,-1,0,&f)==MB_INVALID);
 puts("PASS controller deadzones, analog direction, camera, edge actions, focus, menu, reconnect and simulation gating");}
