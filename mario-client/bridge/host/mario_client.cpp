// SPDX-License-Identifier: GPL-2.0-or-later
#include "mario_client.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#include <string>
#endif
namespace {
MCConfig cfg{.24f,.265f,2.6f,1.8f,30,0,{0,0}};
uint16_t previous=0,blocked=0;bool previousRt=false,blockRt=false,blockLt=false,wasConnected=false,wasAllowed=false,wasMenu=false;
struct Axis{float x,y;};
Axis stick(int16_t x,int16_t y,float dz){float a=x/32768.f,b=y/32768.f;float m=std::hypot(a,b);if(m<=dz)return {};float s=(std::min(m,1.f)-dz)/(1.f-dz)/m;return {a*s,b*s};}
#ifdef _WIN32
using GetFn=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);using SetFn=DWORD (WINAPI*)(DWORD,XINPUT_VIBRATION*);
struct XInput {HMODULE module=nullptr;GetFn get=nullptr;SetFn set=nullptr;bool tried=false;bool vibrating=false;std::chrono::steady_clock::time_point until{};
 void load(){if(tried)return;tried=true;wchar_t sys[MAX_PATH];UINT n=GetSystemDirectoryW(sys,MAX_PATH);if(!n||n>=MAX_PATH)return;
 for(auto name:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}){auto path=std::wstring(sys)+L"\\"+name;module=LoadLibraryW(path.c_str());if(!module)continue;get=reinterpret_cast<GetFn>(GetProcAddress(module,"XInputGetState"));set=reinterpret_cast<SetFn>(GetProcAddress(module,"XInputSetState"));if(get&&set)return;FreeLibrary(module);module=nullptr;get=nullptr;set=nullptr;}}
} xi;
#endif
}
extern "C" {
uint32_t mc_abi_version(){return MC_ABI_VERSION;}
int mc_configure(MCConfig c){if(!std::isfinite(c.left_deadzone)||!std::isfinite(c.right_deadzone)||!std::isfinite(c.yaw_speed)||!std::isfinite(c.pitch_speed)||c.left_deadzone<0||c.left_deadzone>=.95f||c.right_deadzone<0||c.right_deadzone>=.95f||c.yaw_speed<0||c.yaw_speed>10||c.pitch_speed<0||c.pitch_speed>10||!c.trigger_threshold||c.controller_index>3)return MB_INVALID;mc_stop_vibration();cfg=c;mc_reset_input();return MB_OK;}
void mc_reset_input(){previous=blocked=0;previousRt=blockRt=blockLt=wasConnected=wasAllowed=wasMenu=false;}
int mc_poll(MCPad* p){if(!p)return MB_INVALID;*p={};
#ifdef _WIN32
 xi.load();if(!xi.get)return 0;if(xi.vibrating&&std::chrono::steady_clock::now()>=xi.until)mc_stop_vibration();XINPUT_STATE s{};if(xi.get(cfg.controller_index,&s)!=ERROR_SUCCESS){mc_stop_vibration();return 0;}auto& g=s.Gamepad;*p={g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY,g.wButtons,g.bLeftTrigger,g.bRightTrigger,1,0};return 1;
#else
 return 0;
#endif
}
int mc_map_input(MCPad p,uint32_t ctx,float seconds,float yaw,MCFrame* out){if(!out||!std::isfinite(seconds)||seconds<0||!std::isfinite(yaw))return MB_INVALID;*out={};out->motion.camera_yaw=yaw;out->connected=p.connected!=0;
 bool allowed=(ctx&15u)==15u,menu=bool(ctx&MC_MENU),rt=p.rt>=cfg.trigger_threshold,lt=p.lt>=cfg.trigger_threshold;
 if(!p.connected||!allowed){mc_stop_vibration();mc_reset_input();return MB_OK;}
 if(!wasConnected||!wasAllowed||wasMenu!=menu){blocked=p.buttons;blockRt=rt;blockLt=lt;previous=p.buttons;previousRt=rt;}
 blocked&=p.buttons;blockRt=blockRt&&rt;blockLt=blockLt&&lt;
 uint16_t edge=uint16_t(p.buttons&~previous&~blocked);bool rtEdge=rt&&!previousRt&&!blockRt;previous=p.buttons;previousRt=rt;wasConnected=wasAllowed=true;wasMenu=menu;
 auto action=[&](uint16_t b,uint32_t a){if(edge&b)out->actions|=a;};
 action(MC_UP,MC_ACTION_UP);action(MC_DOWN,MC_ACTION_DOWN);action(MC_LEFT,MC_ACTION_LEFT);action(MC_RIGHT,MC_ACTION_RIGHT);action(MC_START,MC_GAME_MENU);
 if(menu){action(MC_A,MC_CONFIRM);action(MC_B,MC_CANCEL);return MB_OK;}
 out->active=1;auto move=stick(p.lx,p.ly,cfg.left_deadzone),cam=stick(p.rx,p.ry,cfg.right_deadzone);float dt=std::min(seconds,.1f);out->yaw_delta=-cam.x*cfg.yaw_speed*dt;out->pitch_delta=cam.y*cfg.pitch_speed*dt;
 out->motion.camera_yaw=std::remainder(yaw+out->yaw_delta,6.28318530718f);out->motion.stick_x=move.x;out->motion.stick_y=move.y;out->motion.jump=bool(p.buttons&MC_A&~blocked);out->motion.attack=bool(p.buttons&MC_B&~blocked);out->motion.crouch=lt&&!blockLt;
 action(MC_X,MC_INTERACT);action(MC_Y,MC_POWER);action(MC_LB,MC_PREV_TARGET);action(MC_RB,MC_NEXT_TARGET);action(MC_BACK,MC_MAP);if(rtEdge)out->actions|=MC_SECONDARY;return MB_OK;
}
int mc_tick(MCPad p,uint32_t ctx,float sec,float yaw,MCFrame* frame,MBUpdate* update){if(!update)return MB_INVALID;*update={};int rc=mc_map_input(p,ctx,sec,yaw,frame);if(rc!=MB_OK)return rc;if(!frame->active){mb_suspend_input();return rc;}return mb_update(sec,frame->motion,update);}
int mc_vibrate(uint16_t l,uint16_t r,uint32_t ms){
#ifdef _WIN32
 xi.load();if(!xi.set||!wasAllowed||!wasConnected||wasMenu)return MB_NOT_READY;XINPUT_VIBRATION v{l,r};if(!ms||(!l&&!r)){mc_stop_vibration();return MB_OK;}if(xi.set(cfg.controller_index,&v)!=ERROR_SUCCESS)return MB_NOT_READY;xi.vibrating=true;xi.until=std::chrono::steady_clock::now()+std::chrono::milliseconds(std::min(ms,1000u));return MB_OK;
#else
 (void)l;(void)r;(void)ms;return MB_NOT_READY;
#endif
}
void mc_stop_vibration(){
#ifdef _WIN32
 if(xi.set&&xi.vibrating){XINPUT_VIBRATION v{};xi.set(cfg.controller_index,&v);xi.vibrating=false;}
#endif
}
}
