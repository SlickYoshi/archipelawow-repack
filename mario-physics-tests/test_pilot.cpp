// SPDX-License-Identifier: GPL-3.0-or-later
#include "MarioPilotPolicy.h"
#include <cassert>
#include <array>
#include <fstream>
#include <iostream>
#include <set>
#include <limits>
using namespace mario_pilot;
int main(int argc,char** argv){
 assert(parse("MARIOPHYS8\tSTART").kind==Command::Start);
 assert(parse("MARIOPHYS8\tSTOP").kind==Command::Stop);
 for(auto bad:{"MARIOPHYS8\tI 1 -9223372036854775808 0 0 0","MARIOPHYS8\tI 1 1001 0 0 0","MARIOPHYS8\tI 1 0 0 3143 0","MARIOPHYS8\tI 1 0 0 0 8","MARIOPHYS8\tI 0 0 0 0 0","MARIOPHYS8\tI 1 0 0 0 0 3509","MARIOPHYS8\tSTART 1","MARIOPHYS8\tI 1 nan 0 0 0","MARIOPHYS8\tI 1 0 0 0 -1"})assert(parse(bad).kind==Command::Invalid);
 Mailbox m;assert(m.accept(parse("MARIOPHYS8\tI 1 0 1000 0 1")));assert(!m.armed&&!m.consume().jump);assert(m.accept(parse("MARIOPHYS8\tI 2 0 0 0 0"))&&m.armed);
 assert(m.accept(parse("MARIOPHYS8\tI 3 0 0 0 1")));assert(m.accept(parse("MARIOPHYS8\tI 4 0 0 0 0")));assert(m.consume().jump&&!m.consume().jump);assert(!m.accept(parse("MARIOPHYS8\tI 3 0 0 0 1")));
 assert(!inside({center.x+25,center.y,center.z}));assert(!inside({std::numeric_limits<float>::quiet_NaN(),0,0}));MBState invalid{};invalid.position=center;invalid.velocity={1000,0,0};invalid.local_health=0x880;assert(!validStep(center,invalid));
 unsigned count=0;for(unsigned i=910000;i<914032;++i)count+=isWeapon(i);assert(count==252);
 std::vector<MBTriangle> t;std::istringstream bad("v 3509 -3390 134\nf 1 2 3\n");assert(!readMesh(bad,t));std::istringstream bad2("v nan -3390 134\n");assert(!readMesh(bad2,t));
 std::cout<<"Protocol bounds, neutral arming, held button/edge latch, sequence rejection, geometry parser and 252 weapon checks passed.\n";
 if(argc!=3)return 0;
 std::ifstream mesh(argv[1]);assert(readMesh(mesh,t)&&t.size()==1112);
 std::ifstream romFile(argv[2],std::ios::binary);std::vector<uint8_t> rom((std::istreambuf_iterator<char>(romFile)),{});assert(rom.size()==8388608);
 assert(mb_open(rom.data(),uint32_t(rom.size()),{center,scale},t.data(),uint32_t(t.size()),center,0)==MB_OK);
 auto run=[&](const char* name,float yaw,std::vector<std::array<int,3>> seq){assert(mb_load_scene({center,scale},t.data(),uint32_t(t.size()),center,yaw)==MB_OK);MBUpdate u{};MBVec3 p=center;unsigned stops=0,events=0;float peak=0,travel=0;std::set<unsigned> actions;bool prime=true;Mailbox box;uint32_t n=0;for(int i=0;i<31;++i){assert(mb_update(1.f/30.f,{yaw,0,0,0,0,0},&u)==MB_OK&&u.steps==1);if(prime){std::cout<<"prime distance "<<distance(p,u.state.position)<<" health="<<u.state.local_health<<"\n";assert(distance(p,u.state.position)<=.75f);prime=false;}assert(validStep(p,u.state));p=u.state.position;}
 auto start=p;box.accept({Command::Input,++n,0,0,int(yaw*1000),0});for(auto row:seq){box.accept({Command::Input,++n,0,row[0]*1000,int(yaw*1000),row[1]|(row[2]<<2)});assert(mb_update(1.f/30.f,box.consume(),&u)==MB_OK&&u.steps==1);if(!validStep(p,u.state)){++stops;break;}p=u.state.position;actions.insert(u.state.action);peak=std::max(peak,p.z-start.z);travel=std::max(travel,std::hypot(p.x-start.x,p.y-start.y));for(unsigned i=0;i<u.event_count;++i)events+=u.events[i].kind==MB_GROUND_POUND;}
 std::cout<<name<<": peak="<<peak<<" travel="<<travel<<" groundpounds="<<events<<" boundary_stops="<<stops<<" actions=";for(auto a:actions)std::cout<<std::hex<<a<<" ";std::cout<<std::dec<<"\n";return std::pair{actions,events};};
 std::vector<std::array<int,3>> seq;seq={{0,1,0}};seq.insert(seq.end(),7,{0,0,0});seq.push_back({0,0,1});seq.insert(seq.end(),75,{0,0,0});auto gp=run("ground pound",0,seq);assert(gp.second==1&&gp.first.count(0x0080023c));
 seq.assign(8,{0,0,1});seq.push_back({0,1,1});seq.insert(seq.end(),65,{0,0,0});auto bf=run("backflip",0,seq);assert(bf.first.count(0x01000883));
 seq.assign(22,{1,0,0});seq.push_back({1,0,1});seq.push_back({1,1,1});seq.insert(seq.end(),35,{1,0,0});seq.insert(seq.end(),30,{0,0,0});auto lj=run("long jump",-1.5707963f,seq);assert(lj.first.count(0x03000888));
 mb_close();std::cout<<"Real Stratholme input-to-authoritative-segment simulation passed. No Warcraft packets/splines executed in this offline test.\n";
}
