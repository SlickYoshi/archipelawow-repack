// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mario_bridge.h"
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
namespace mario_test {
constexpr int Side=13; constexpr float Step=2.f, Radius=12.f, SafeRadius=10.f;
struct Height {float z=0; bool valid=false;};
using Grid=std::array<Height,Side*Side>;
inline bool finite(MBVec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline MBVec3 point(MBVec3 center,int x,int y,Height h){return {center.x+(x-Side/2)*Step,center.y+(y-Side/2)*Step,h.z};}
inline std::vector<MBTriangle> triangulate(MBVec3 center,const Grid& g){
 std::vector<MBTriangle> result; if(!finite(center))return result;
 auto emit=[&](int ax,int ay,int bx,int by,int cx,int cy){
  auto a=g[ay*Side+ax],b=g[by*Side+bx],c=g[cy*Side+cx];
  if(!a.valid||!b.valid||!c.valid||!std::isfinite(a.z)||!std::isfinite(b.z)||!std::isfinite(c.z))return;
  if(std::max({a.z,b.z,c.z})-std::min({a.z,b.z,c.z})>2.5f)return;
  MBTriangle t{};t.v[0]=point(center,ax,ay,a);t.v[1]=point(center,bx,by,b);t.v[2]=point(center,cx,cy,c); result.push_back(t);
 };
 for(int y=0;y<Side-1;++y)for(int x=0;x<Side-1;++x){emit(x,y,x+1,y,x+1,y+1);emit(x,y,x+1,y+1,x,y+1);}
 return result;
}
inline bool within(MBVec3 center,MBVec3 p){return finite(p)&&std::abs(p.x-center.x)<SafeRadius&&std::abs(p.y-center.y)<SafeRadius&&std::abs(p.z-center.z)<8.f;}
}
