// Real ROM integration test: native controller -> SM64 -> movement/spell intents.
#include "physics_driver.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <iostream>
int main(int argc,char** argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> rom((std::istreambuf_iterator<char>(f)),{});assert(rom.size()==8388608);
 std::vector<MBTriangle> tri;for(int y=-6;y<6;++y)for(int x=-6;x<6;++x){float a=x*8.f,b=y*8.f;MBTriangle t{};t.v[0]={a,b,0};t.v[1]={a+8,b,0};t.v[2]={a+8,b+8,0};tri.push_back(t);t.v[1]=t.v[2];t.v[2]={a,b+8,0};tri.push_back(t);}
 MBFrame world{{0,0,0},50};assert(mb_open(rom.data(),rom.size(),world,tri.data(),tri.size(),{0,0,.4f},0)==MB_OK);
 mario_physics::Driver d;MCPad pad{};pad.connected=1;MCFrame control{};MBUpdate u{};constexpr float dt=1.f/30.f;constexpr unsigned ctx=MC_FOCUS|MC_ENROLLED|MC_APPROVED_MAP|MC_CAN_MOVE;
 auto step=[&](float camera,float facing,int x,int y,unsigned btn,bool falling=false){pad.lx=x;pad.ly=y;pad.buttons=btn;assert(mc_map_input(pad,ctx,dt,camera,&control)==MB_OK);assert(mb_update(dt,control.motion,&u)==MB_OK&&u.steps==1);return d.step(control,u,facing,dt,falling,true);};
 auto reset=[&](float yaw){assert(mb_load_scene(world,tri.data(),tri.size(),{0,0,.4f},yaw)==MB_OK);d.reset();mc_reset_input();for(int i=0;i<31;++i)step(yaw,yaw,0,0,0);};
 for(float yaw:{0.f,1.5707963f,3.1415926f,-1.5707963f}){reset(yaw);int forward=0;for(int i=0;i<20;++i)forward+=step(yaw,yaw,0,32767,0).forward;assert(forward>=10);mario_physics::Intent o;for(int i=0;i<12;++i)o=step(yaw,yaw,0,0,0);assert(!o.forward&&!o.left&&!o.right);}
 reset(0);int turns=0;for(int i=0;i<20;++i)turns+=step(0,0,-32767,0,0).left;assert(turns>=10);
 reset(0);int jumps=0;float peak=0;for(int i=0;i<100;++i){jumps+=step(0,0,0,0,i<4?MC_A:0,u.state.position.z>.15f).jump;peak=std::max(peak,u.state.position.z);}assert(jumps==1&&peak>1);
 reset(0);std::vector<unsigned> attacks;for(int i=0;i<90;++i){auto a=step(0,0,0,0,(i==0||i==12||i==24)?MC_B:0);if(a.attack)attacks.push_back(a.attack);}assert((attacks==std::vector<unsigned>{MB_PUNCH,MB_PUNCH,MB_KICK}));
 reset(0);for(int i=0;i<20;++i)step(0,0,0,32767,0);auto disabled=d.step(control,u,0,dt,false,false);assert(!disabled.forward&&!disabled.jump&&!disabled.attack&&!d.armed);mb_close();
 std::cout<<"Real libsm64 -> native movement intents: four headings, stop, turn, one jump (native simulation peak "<<peak<<" yards), punch/punch/kick, inactive reset passed.\n";
}
