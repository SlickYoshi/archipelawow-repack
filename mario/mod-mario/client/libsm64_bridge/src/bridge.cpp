// SPDX-License-Identifier: GPL-2.0-or-later
#include "mario_bridge.h"
#include <libsm64.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace {
constexpr double dt=1.0/30.0;
constexpr float localLimit=8000.f; // conservative local scene budget
constexpr uint32_t punchFlag=0x00100000, kickFlag=0x00200000, metalFlag=4;
constexpr uint32_t groundPoundLand=0x0080023c, jumpKick=0x018008ac, slideKick=0x018008aa;
constexpr uint32_t maxTriangles=100000;
bool finite(MBVec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
bool validFrame(MBFrame f){return finite(f.origin)&&std::isfinite(f.units_per_yard)&&f.units_per_yard>=10&&f.units_per_yard<=200;}
MBVec3 toLocal(MBFrame f,MBVec3 p){float s=f.units_per_yard;return {(p.y-f.origin.y)*s,(p.z-f.origin.z)*s,(p.x-f.origin.x)*s};}
MBVec3 toWorld(MBFrame f,float x,float y,float z){float s=f.units_per_yard;return {z/s+f.origin.x,x/s+f.origin.y,y/s+f.origin.z};}
MBVec3 normalToWorld(float x,float y,float z){return {z,x,y};}
bool localValid(MBVec3 p){return finite(p)&&std::abs(p.x)<=localLimit&&std::abs(p.y)<=localLimit&&std::abs(p.z)<=localLimit;}
float yawWrap(float a){return std::clamp(std::remainder(a,6.28318530718f),-3.1415f,3.1415f);}
struct Session {
 MBFrame frame{}; int32_t id=-1; bool initialized=false, haveMesh=false, metal=false, water=false, suppressAttack=false;
 int waterLevel=-10000; double acc=0; uint32_t tick=0, prevKind=0; bool prevJump=false,prevAttack=false,prevCrouch=false, pendingJump=false,pendingAttack=false,pendingCrouch=false;
 std::vector<SM64Surface> surfaces; std::vector<uint8_t> rom;
 std::array<uint8_t,MB_ATLAS_BYTES> atlas{};
 std::array<float,MB_MAX_VERTICES*3> pos{},norm{},color{};
 std::array<float,MB_MAX_VERTICES*2> uv{};
 SM64MarioState raw{}; SM64MarioGeometryBuffers geo{pos.data(),norm.data(),color.data(),uv.data(),0};
 MBState state{};
 ~Session(){if(id>=0)sm64_mario_delete(id);if(initialized)sm64_global_terminate();}
};
std::unique_ptr<Session> session;
static_assert(MB_MAX_VERTICES==SM64_GEO_MAX_TRIANGLES*3);
static_assert(MB_ATLAS_BYTES==SM64_TEXTURE_WIDTH*SM64_TEXTURE_HEIGHT*4);
std::vector<SM64Surface> convert(MBFrame f,const MBTriangle* t,uint32_t n){
 std::vector<SM64Surface> result; result.reserve(n);
 for(uint32_t i=0;i<n;++i){
  SM64Surface v{};v.type=t[i].type;v.force=t[i].force;v.terrain=t[i].terrain;
  for(int j=0;j<3;++j){auto p=toLocal(f,t[i].v[j]);if(!localValid(p))return {};v.vertices[j][0]=int32_t(std::lround(p.x));v.vertices[j][1]=int32_t(std::lround(p.y));v.vertices[j][2]=int32_t(std::lround(p.z));}
  int64_t a[3],b[3];for(int k=0;k<3;++k){a[k]=int64_t(v.vertices[1][k])-v.vertices[0][k];b[k]=int64_t(v.vertices[2][k])-v.vertices[0][k];}
  if(a[1]*b[2]-a[2]*b[1]==0&&a[2]*b[0]-a[0]*b[2]==0&&a[0]*b[1]-a[1]*b[0]==0)continue;
  result.push_back(v);
 } return result;
}
int scene(Session& s,MBFrame f,const MBTriangle* t,uint32_t n,MBVec3 spawn,float yaw){
 if(!validFrame(f)||!t||!n||n>maxTriangles||!finite(spawn)||!std::isfinite(yaw)||!localValid(toLocal(f,spawn)))return MB_INVALID;
 auto tris=convert(f,t,n);if(tris.empty())return MB_INVALID;
 // Drop Mario before replacing surfaces, because the library holds floor pointers.
 if(s.id>=0){sm64_mario_delete(s.id);s.id=-1;}
 s.haveMesh=false;s.geo.numTrianglesUsed=0;s.surfaces=std::move(tris);s.frame=f;
 sm64_static_surfaces_load(s.surfaces.data(),uint32_t(s.surfaces.size()));
 auto p=toLocal(f,spawn);auto floor=sm64_surface_find_floor_height(p.x,p.y,p.z);
 if(!std::isfinite(floor)||floor < -localLimit||floor>p.y+80.f)return MB_NO_FLOOR;
 s.id=sm64_mario_create(p.x,p.y,p.z);if(s.id<0)return MB_NO_FLOOR;
 sm64_set_mario_faceangle(s.id,yawWrap(yaw));s.acc=0;s.tick=0;s.prevKind=0;s.raw={};s.metal=false;s.water=false;s.suppressAttack=false;s.waterLevel=-10000;
 s.prevJump=s.prevAttack=s.prevCrouch=s.pendingJump=s.pendingAttack=s.pendingCrouch=false;
 s.state={};s.state.position=spawn;s.state.facing=yawWrap(yaw);return MB_OK;
}
uint32_t attackKind(SM64MarioState const& r){
 if(r.action==groundPoundLand)return MB_GROUND_POUND;
 if((r.flags&kickFlag)||r.action==jumpKick||r.action==slideKick)return MB_KICK;
 if(r.flags&punchFlag)return MB_PUNCH;
 return 0;
}
void syncState(Session& s){auto& r=s.raw;auto& st=s.state;st.position=toWorld(s.frame,r.position[0],r.position[1],r.position[2]);float v=30.f/s.frame.units_per_yard;st.velocity={r.velocity[2]*v,r.velocity[0]*v,r.velocity[1]*v};st.facing=r.faceAngle;st.tick=s.tick;st.action=r.action;st.flags=r.flags;st.anim_id=r.animID;st.anim_frame=r.animFrame;st.local_health=r.health;}
}
extern "C" {
uint32_t mb_abi_version(){return MB_ABI_VERSION;}
int mb_open(const uint8_t* rom,uint32_t size,MBFrame f,const MBTriangle* t,uint32_t n,MBVec3 spawn,float yaw){
 if(session)return MB_BUSY;
 if(!rom||size!=8388608u||rom[0]!=0x80||rom[1]!=0x37||rom[2]!=0x12||rom[3]!=0x40)return MB_INVALID;
 try {auto s=std::make_unique<Session>();s->rom.assign(rom,rom+size);sm64_global_init(s->rom.data(),s->atlas.data());s->initialized=true;int ret=scene(*s,f,t,n,spawn,yaw);if(ret!=MB_OK)return ret;session=std::move(s);return MB_OK;}catch(...){return MB_INTERNAL;}
}
void mb_close(){session.reset();}
int mb_load_scene(MBFrame f,const MBTriangle* t,uint32_t n,MBVec3 spawn,float yaw){if(!session)return MB_NOT_READY;try{return scene(*session,f,t,n,spawn,yaw);}catch(...){return MB_INTERNAL;}}
int mb_update(float seconds,MBInput in,MBUpdate* out){
 if(!session||session->id<0)return MB_NOT_READY;
 if(!out||!std::isfinite(seconds)||seconds<0||!std::isfinite(in.camera_yaw)||!std::isfinite(in.stick_x)||!std::isfinite(in.stick_y))return MB_INVALID;
 auto& s=*session;*out={};
 s.pendingJump|=in.jump&&!s.prevJump;s.pendingAttack|=in.attack&&!s.prevAttack;s.pendingCrouch|=in.crouch&&!s.prevCrouch;
 s.prevJump=in.jump!=0;s.prevAttack=in.attack!=0;s.prevCrouch=in.crouch!=0;
 // Bound work after stalls; never fast-forward many physical ticks on the render thread.
 s.acc+=std::min(double(seconds),dt*MB_MAX_EVENTS);if(seconds>dt*MB_MAX_EVENTS)out->dropped_time=1;
 float x=std::clamp(in.stick_x,-1.f,1.f),y=std::clamp(in.stick_y,-1.f,1.f);float mag=std::hypot(x,y);if(mag>1){x/=mag;y/=mag;}
 while(s.acc+1e-8>=dt&&out->steps<MB_MAX_EVENTS){
  s.acc=std::max(0.0,s.acc-dt);SM64MarioInputs native{};native.camLookX=-std::sin(in.camera_yaw);native.camLookZ=-std::cos(in.camera_yaw);native.stickX=-x;native.stickY=y;
  native.buttonA=uint8_t(s.prevJump||s.pendingJump);native.buttonB=uint8_t(s.prevAttack||s.pendingAttack);native.buttonZ=uint8_t(s.prevCrouch||s.pendingCrouch);
  s.pendingJump=s.pendingAttack=s.pendingCrouch=false;
  sm64_set_mario_water_level(s.id,s.water?s.waterLevel:-10000);
  sm64_mario_tick(s.id,&native,&s.raw,&s.geo);++s.tick;++out->steps;
  MBVec3 p{s.raw.position[0],s.raw.position[1],s.raw.position[2]};if(!localValid(p)||s.geo.numTrianglesUsed>SM64_GEO_MAX_TRIANGLES){sm64_mario_delete(s.id);s.id=-1;s.haveMesh=false;return MB_INTERNAL;}
  // Mirror cap flag from server aura after native simulation; no local invulnerability is authoritative.
  if(bool(s.raw.flags&metalFlag)!=s.metal){s.raw.flags=s.metal?(s.raw.flags|metalFlag):(s.raw.flags&~metalFlag);sm64_set_mario_state(s.id,s.raw.flags);}
  s.haveMesh=true;syncState(s);uint32_t k=attackKind(s.raw);
  if(!k)s.suppressAttack=false;
  if(k&&k!=s.prevKind&&!s.suppressAttack){auto& e=out->events[out->event_count++];e={s.tick,k,s.state.position,s.state.facing};}s.prevKind=k;
 }
 if(s.acc>=dt){s.acc=std::fmod(s.acc,dt);out->dropped_time=1;}out->state=s.state;return MB_OK;
}
void mb_suspend_input(){if(!session)return;auto& s=*session;s.acc=0;s.prevJump=s.prevAttack=s.prevCrouch=s.pendingJump=s.pendingAttack=s.pendingCrouch=false;s.suppressAttack=true;}
int mb_correct(MBVec3 position,float yaw){
 if(!session||session->id<0)return MB_NOT_READY;auto& s=*session;auto p=toLocal(s.frame,position);
 if(!localValid(p)||!std::isfinite(yaw))return MB_INVALID;
 // Correction clears momentum and pending attacks. Full map transitions use mb_load_scene.
 sm64_set_mario_position(s.id,p.x,p.y,p.z);sm64_set_mario_velocity(s.id,0,0,0);sm64_set_mario_forward_velocity(s.id,0);sm64_set_mario_faceangle(s.id,yawWrap(yaw));
 s.state.position=position;s.state.velocity={};s.state.facing=yawWrap(yaw);s.haveMesh=false;s.suppressAttack=true;s.pendingJump=s.pendingAttack=s.pendingCrouch=false;return MB_OK;
}
int mb_set_metal(uint8_t enabled){if(!session||session->id<0)return MB_NOT_READY;auto& s=*session;s.metal=enabled!=0;if(s.haveMesh){s.raw.flags=s.metal?(s.raw.flags|metalFlag):(s.raw.flags&~metalFlag);sm64_set_mario_state(s.id,s.raw.flags);}return MB_OK;}
int mb_set_water(float z,uint8_t enabled){if(!session||session->id<0)return MB_NOT_READY;auto& s=*session;float h=(z-s.frame.origin.z)*s.frame.units_per_yard;if(enabled&&(!std::isfinite(h)||std::abs(h)>localLimit))return MB_INVALID;s.water=enabled!=0;s.waterLevel=enabled?int(std::lround(h)):-10000;return MB_OK;}
int mb_copy_mesh(MBVertex* out,uint32_t cap){if(!session||!session->haveMesh)return MB_NOT_READY;auto& s=*session;uint32_t n=s.geo.numTrianglesUsed*3u;if(!out||cap<n)return MB_INVALID;for(uint32_t i=0;i<n;++i){uint32_t j=i*3,u=i*2;out[i]={toWorld(s.frame,s.pos[j],s.pos[j+1],s.pos[j+2]),normalToWorld(s.norm[j],s.norm[j+1],s.norm[j+2]),s.color[j],s.color[j+1],s.color[j+2],s.uv[u],s.uv[u+1]};}return int(n);}
int mb_copy_atlas(uint8_t* out,uint32_t cap){if(!session)return MB_NOT_READY;if(!out||cap<MB_ATLAS_BYTES)return MB_INVALID;std::copy(session->atlas.begin(),session->atlas.end(),out);return int(MB_ATLAS_BYTES);}
}
