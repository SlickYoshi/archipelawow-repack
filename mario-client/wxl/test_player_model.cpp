#include "player_model.h"
#include "../bridge/host/render_projection.h"
#include "weapon_trigger.h"
#include <cassert>
#include <iostream>
using namespace mario_model;
static bool close(float a,float b){return std::abs(a-b)<.001f;}
int main(){float m[16];MBVec3 root{12,-7,4},player{1234,-321,17};assert(anchor(root,.0f,player,1.57079632679f,.65f,m));
 auto p=mario_render::clip(root,m);assert(close(p.x,player.x)&&close(p.y,player.y)&&close(p.z,player.z)&&close(p.w,1));
 p=mario_render::clip({13,-7,6},m);assert(close(p.x,player.x)&&close(p.y,player.y+.65f)&&close(p.z,player.z+1.3f));
 for(int i=0;i<360;i+=5){float yaw=i*3.14159265f/180;assert(anchor(root,-1,player,yaw,.65f,m));p=mario_render::clip(root,m);assert(close(p.x,player.x)&&close(p.y,player.y)&&close(p.z,player.z));}
 MBVec3 target{};for(int i=0;i<360;i+=5){float a=i*3.14159265f/180;MBVec3 eye{player.x+10*std::cos(a),player.y+10*std::sin(a),player.z+3};assert(cameraAim(eye,{player.x,player.y,player.z+4},player,target));assert(close(target.x,player.x)&&close(target.y,player.y)&&close(target.z,player.z+1));}
 assert(!cameraAim({player.x,player.y,player.z+1},player,player,target));assert(!cameraAim({player.x+10,player.y,player.z},{player.x+20,player.y,player.z},player,target));
 Motion motion;motion.sample({0,0,0},0,.033f,false);auto in=motion.sample({.23f,0,0},0,.033f,false);assert(in.stick_y>0);in=motion.sample({30,0,0},0,.033f,false);assert(in.stick_y==0);assert(worldQueue(0x00821C77u)&&worldQueue(0x00822AB5u)&&!worldQueue(0x00824FC0u));
 unsigned n=0;for(unsigned i=910000;i<914032;++i)n+=mario_test::isMarioWeapon(i);assert(n==252);std::cout<<"Player anchor, yaw sweep, motion, call-site scope, weapon IDs passed\n";}
