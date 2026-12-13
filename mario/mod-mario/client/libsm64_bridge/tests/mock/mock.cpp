// SPDX-License-Identifier: GPL-2.0-or-later
#include "libsm64.h"
#include <algorithm>
#include <cassert>
#include <cmath>
SM64MarioState st{};bool ready=false,alive=false,floorFound=false;int tickCount=0;SM64MarioInputs lastInput{};int lastWater=0;SM64Surface firstSurface{};
extern "C" {
void sm64_global_init(const uint8_t*,uint8_t* a){assert(!ready);ready=true;std::fill(a,a+704*64*4,42);}
void sm64_global_terminate(){assert(!alive);ready=false;}
void sm64_static_surfaces_load(const SM64Surface* p,uint32_t n){assert(ready&&!alive);firstSurface=*p;floorFound=n&&p[0].vertices[0][1]==0;}
float sm64_surface_find_floor_height(float,float,float){return floorFound?0:-11000;}
int32_t sm64_mario_create(float x,float y,float z){assert(ready&&!alive);if(!floorFound)return -1;alive=true;st={};st.health=0x880;sm64_set_mario_position(0,x,y,z);return 0;}
void sm64_mario_delete(int32_t){assert(alive);alive=false;}
void sm64_mario_tick(int32_t,const SM64MarioInputs* i,SM64MarioState* o,SM64MarioGeometryBuffers* g){assert(alive);lastInput=*i;++tickCount;st.velocity[2]=i->stickY*10;st.position[2]+=st.velocity[2];st.flags=(st.flags&4)|(i->buttonB?(i->buttonZ?0x200000:0x100000):0);st.action=i->buttonZ&&!i->buttonB?0x0080023c:0;st.animFrame++;*o=st;g->numTrianglesUsed=1;for(int j=0;j<3;++j){g->position[j*3]=st.position[0];g->position[j*3+1]=st.position[1]+j;g->position[j*3+2]=st.position[2];g->normal[j*3]=0;g->normal[j*3+1]=1;g->normal[j*3+2]=0;g->color[j*3]=1;g->color[j*3+1]=0;g->color[j*3+2]=0;g->uv[j*2]=g->uv[j*2+1]=0;}}
void sm64_set_mario_faceangle(int32_t,float y){st.faceAngle=y;}
void sm64_set_mario_position(int32_t,float x,float y,float z){st.position[0]=x;st.position[1]=y;st.position[2]=z;}
void sm64_set_mario_velocity(int32_t,float x,float y,float z){st.velocity[0]=x;st.velocity[1]=y;st.velocity[2]=z;}
void sm64_set_mario_forward_velocity(int32_t,float v){st.forwardVelocity=v;}
void sm64_set_mario_water_level(int32_t,int v){lastWater=v;}
void sm64_set_mario_state(int32_t,uint32_t f){st.flags=f;}
}
