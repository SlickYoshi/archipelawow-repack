// Local integration smoke test; link to the real bridge and pass your own verified US ROM.
#include "player_model.h"
#include "../bridge/host/render_projection.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <iostream>
int main(int argc,char** argv){assert(argc==2);std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> rom((std::istreambuf_iterator<char>(f)),{});assert(rom.size()==8388608);
 std::vector<MBTriangle> tri;for(int y=-6;y<6;++y)for(int x=-6;x<6;++x){float a=x*8.f,b=y*8.f;MBTriangle t{};t.v[0]={a,b,0};t.v[1]={a+8,b,0};t.v[2]={a+8,b+8,0};tri.push_back(t);t.v[1]=t.v[2];t.v[2]={a,b+8,0};tri.push_back(t);}
 assert(mb_open(rom.data(),rom.size(),{{0,0,0},50.f},tri.data(),tri.size(),{0,0,.4f},0)==MB_OK);MBUpdate u{};MBInput in{};std::vector<MBVertex> mesh(MB_MAX_VERTICES);unsigned recenters=0;float minH=100,maxH=-100;
 for(int i=0;i<900;++i){float yaw=i*.03f;MBVec3 player{1500+i*.1f,-400+i*.04f,90+std::sin(i*.01f)};in.camera_yaw=yaw;in.stick_y=(i%200<150)?1.f:0.f;in.jump=i%100==25;
 if(std::hypot(u.state.position.x,u.state.position.y)>35||std::abs(u.state.position.z)>8){assert(mb_correct({0,0,.4f},yaw)==MB_OK);++recenters;}
 assert(mb_update(1.f/30,in,&u)==MB_OK&&u.steps==1);int n=mb_copy_mesh(mesh.data(),mesh.size());assert(n>0&&n%3==0);float world[16];assert(mario_model::anchor(u.state.position,u.state.facing,player,yaw,mario_model::scale,world));auto root=mario_render::clip(u.state.position,world);assert(std::abs(root.x-player.x)<.001f&&std::abs(root.y-player.y)<.001f&&std::abs(root.z-player.z)<.001f);float lo=1000,hi=-1000;for(int j=0;j<n;++j){auto p=mario_render::clip(mesh[j].position,world);assert(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z));assert(std::abs(p.x-player.x)<5&&std::abs(p.y-player.y)<5&&std::abs(p.z-player.z)<5);lo=std::min(lo,p.z-player.z);hi=std::max(hi,p.z-player.z);}minH=std::min(minH,lo);maxH=std::max(maxH,hi);}
 mb_close();std::cout<<"Real pose stage: 900 native ticks, "<<recenters<<" recenters; anchor and vertex bounds passed; pose Z range "<<minH<<" to "<<maxH<<" yards relative to player.\n";}
