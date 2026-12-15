// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mario_bridge.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
namespace mario_pilot {
constexpr unsigned map=329;
constexpr MBVec3 center{3509.56f,-3390.44f,134.26f};
constexpr float scale=50.f, radius=24.f, vertical=18.f;
constexpr unsigned leaseMs=900;
constexpr char prefix[]="MARIOPHYS8\t";
inline bool finite(MBVec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline float distance(MBVec3 a,MBVec3 b){return std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z);}
inline bool inside(MBVec3 p){return finite(p)&&std::abs(p.x-center.x)<=radius&&std::abs(p.y-center.y)<=radius&&std::abs(p.z-center.z)<=vertical;}
inline bool isWeapon(unsigned id){return id>=910000&&id<914032&&(id-910000)%16==14;}
// Client may supply only bounded input intent. No coordinates, velocity, action ID or damage.
struct Command { enum Kind{Invalid,Start,Stop,Input} kind=Invalid; uint32_t seq=0; int x=0,y=0,yaw=0,buttons=0; };
inline Command parse(std::string const& s){
 if(s.size()>96||s.compare(0,sizeof(prefix)-1,prefix)!=0)return {};
 std::istringstream in(s.substr(sizeof(prefix)-1));std::string op,extra;in>>op;Command c;
 if(op=="START")c.kind=Command::Start;else if(op=="STOP")c.kind=Command::Stop;
 else if(op=="I"){long long seq=0,x=0,y=0,yaw=0,b=0;if(!(in>>seq>>x>>y>>yaw>>b)||seq<1||seq>2147483647||x< -1000||x>1000||y< -1000||y>1000||yaw< -3142||yaw>3142||b<0||b>7)return {};c={Command::Input,uint32_t(seq),int(x),int(y),int(yaw),int(b)};}
 else return {};
 if(in>>extra)return {};return c;
}
struct Mailbox {
 uint32_t seq=0; unsigned held=0,pressed=0; int x=0,y=0,yaw=0;
 bool armed=false;
 bool accept(Command c){if(c.kind!=Command::Input||c.seq<=seq)return false;seq=c.seq;
  if(!armed){if(c.buttons||std::abs(c.x)>100||std::abs(c.y)>100)return true;armed=true;}
  pressed|=unsigned(c.buttons)&~held;held=unsigned(c.buttons);x=c.x;y=c.y;yaw=c.yaw;return true;}
 MBInput consume(){unsigned b=held|pressed;pressed=0;return {yaw/1000.f,x/1000.f,y/1000.f,uint8_t(b&1),uint8_t((b>>1)&1),uint8_t((b>>2)&1)};}
};
// Strict parser for the exporter format (v x y z; f i j k). All geometry is
// supplied by the server operator; client messages never carry collision data.
inline bool readMesh(std::istream& file,std::vector<MBTriangle>& triangles){
 std::vector<MBVec3> vertices;std::vector<MBTriangle> out;std::string line;
 while(std::getline(file,line)){
  if(line.size()>256)return false;std::istringstream in(line);std::string tag,extra;if(!(in>>tag)||tag[0]=='#')continue;
  if(tag=="v"){MBVec3 p;if(!(in>>p.x>>p.y>>p.z)||!finite(p)||distance(p,center)>150.f||vertices.size()>=300000||in>>extra)return false;vertices.push_back(p);}
  else if(tag=="f"){unsigned a,b,c;if(!(in>>a>>b>>c)||!a||!b||!c||a>vertices.size()||b>vertices.size()||c>vertices.size()||out.size()>=100000||in>>extra)return false;MBTriangle t{};t.v[0]=vertices[a-1];t.v[1]=vertices[b-1];t.v[2]=vertices[c-1];out.push_back(t);}
  else return false;
 }
 if(out.empty()||file.bad())return false;triangles=std::move(out);return true;
}
// The pilot cannot cross the conservative interior of the exported collision area.
// Per-tick bounds also catch native runtime failure (NaN, corruption, implausible motion).
inline const char* stepFailure(MBVec3 prior, MBState const& s){
 if(!inside(prior))return "prior position outside pilot boundary";
 if(!finite(s.position))return "nonfinite native position";
 if(!inside(s.position))return "native position outside pilot boundary";
 if(!finite(s.velocity)||!std::isfinite(s.facing))return "nonfinite native velocity/facing";
 if(distance(prior,s.position)>3.f)return "native displacement exceeds limit";
 if(distance(s.velocity,{})>90.f)return "native speed exceeds limit";
 if(s.local_health<=0xFF)return "native health depleted";
 return nullptr;
}
inline bool validStep(MBVec3 prior,MBState const& s){return stepFailure(prior,s)==nullptr;}
}
