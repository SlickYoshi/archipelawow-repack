// SPDX-License-Identifier: GPL-2.0-or-later
#include "mario_bridge.h"
#include "libsm64.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>
extern SM64MarioInputs lastInput;extern int tickCount,lastWater;extern SM64Surface firstSurface;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);}}while(0)
bool near(float a,float b){return std::abs(a-b)<0.001f;}
int main(){
 std::vector<uint8_t> rom(8388608);MBFrame f{{100,200,300},50};MBTriangle tris[1]={{{{99,199,300},{101,199,300},{101,201,300}},0,0,0}};MBVec3 spawn{100,200,300};
 CHECK(mb_open(rom.data(),rom.size(),f,tris,1,spawn,0)==MB_INVALID);rom[0]=0x80;rom[1]=0x37;rom[2]=0x12;rom[3]=0x40;
 CHECK(mb_open(rom.data(),rom.size(),f,tris,1,spawn,0)==MB_OK);CHECK(mb_open(rom.data(),rom.size(),f,tris,1,spawn,0)==MB_BUSY);
 CHECK(firstSurface.vertices[0][0]==-50&&firstSurface.vertices[0][1]==0&&firstSurface.vertices[0][2]==-50);
 MBUpdate u{};MBInput i{};i.stick_y=1;i.camera_yaw=1.5707963f;i.attack=1;
 CHECK(mb_update(1.f/60,i,&u)==MB_OK&&u.steps==0);i.attack=0;
 CHECK(mb_update(1.f/60,i,&u)==MB_OK&&u.steps==1&&u.event_count==1&&u.events[0].kind==MB_PUNCH&&lastInput.buttonB);
 CHECK(near(lastInput.camLookX,-1)&&near(lastInput.camLookZ,0));CHECK(near(u.state.position.x,100.2)&&near(u.state.velocity.x,6));
 CHECK(mb_update(1.f/30,i,&u)==MB_OK&&u.event_count==0&&!lastInput.buttonB);
 i.attack=1;i.crouch=1;CHECK(mb_update(1.f/30,i,&u)==MB_OK&&u.events[0].kind==MB_KICK);
 i.attack=0;CHECK(mb_update(1.f/30,i,&u)==MB_OK&&u.event_count==1&&u.events[0].kind==MB_GROUND_POUND);
 CHECK(mb_update(1.f/30,i,&u)==MB_OK&&u.event_count==0);
 CHECK(mb_set_metal(1)==MB_OK&&mb_set_water(302,1)==MB_OK);CHECK(mb_update(1.f/30,i,&u)==MB_OK&&(u.state.flags&4)&&lastWater==100);
 CHECK(mb_set_metal(0)==MB_OK&&mb_update(1.f/30,i,&u)==MB_OK&&!(u.state.flags&4));
 MBVertex mesh[3];CHECK(mb_copy_mesh(mesh,2)==MB_INVALID&&mb_copy_mesh(mesh,3)==3&&near(mesh[0].normal.z,1));
 std::vector<uint8_t> atlas(MB_ATLAS_BYTES);CHECK(mb_copy_atlas(atlas.data(),atlas.size())==MB_ATLAS_BYTES&&atlas[0]==42);
 CHECK(mb_correct(spawn,0)==MB_OK&&mb_copy_mesh(mesh,3)==MB_NOT_READY);i={};CHECK(mb_update(1.f/30,i,&u)==MB_OK&&near(u.state.position.x,100));
 CHECK(mb_update(20,i,&u)==MB_OK&&u.steps==8&&u.dropped_time);CHECK(mb_update(std::numeric_limits<float>::quiet_NaN(),i,&u)==MB_INVALID);
 CHECK(mb_load_scene(f,tris,1,spawn,0)==MB_OK);CHECK(mb_update(1.f/30,i,&u)==MB_OK&&u.state.tick==1);
 auto invalid=tris[0];for(auto& p:invalid.v)p.z+=1;CHECK(mb_load_scene(f,&invalid,1,spawn,0)==MB_NO_FLOOR);CHECK(mb_update(1.f/30,i,&u)==MB_NOT_READY);
 CHECK(mb_load_scene(f,tris,1,spawn,0)==MB_OK);mb_close();CHECK(mb_update(1.f/30,i,&u)==MB_NOT_READY);mb_close();
 std::cout<<"bridge tests passed (mock libsm64; no real physics tested)\n";
}
