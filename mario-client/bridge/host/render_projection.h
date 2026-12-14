// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mario_bridge.h"
#include <cmath>
namespace mario_render {
struct Clip {float x,y,z,w;};
struct Screen {float x,y,z,rhw;};
struct Viewport {float x,y,width,height,minZ,maxZ;};
// D3D row-vector convention: [x y z 1] * M.
inline Clip clip(MBVec3 p,const float* m){return {
 p.x*m[0]+p.y*m[4]+p.z*m[8]+m[12],
 p.x*m[1]+p.y*m[5]+p.z*m[9]+m[13],
 p.x*m[2]+p.y*m[6]+p.z*m[10]+m[14],
 p.x*m[3]+p.y*m[7]+p.z*m[11]+m[15]};}
inline bool validClip(Clip p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::isfinite(p.w);}
// Homogeneous D3D clip volume, before perspective divide. A triangle sharing any
// outside plane across all three vertices cannot rasterize. Crossing triangles
// remain eligible; the hardware clips them. This is not an occlusion test.
inline unsigned outcode(Clip p){if(!validClip(p))return 127u;
 return (p.x < -p.w?1u:0u)|(p.x > p.w?2u:0u)|(p.y < -p.w?4u:0u)|(p.y > p.w?8u:0u)|(p.z < 0?16u:0u)|(p.z > p.w?32u:0u)|(p.w <= 0?64u:0u);}
inline bool potentiallyVisible(Clip a,Clip b,Clip c){return validClip(a)&&validClip(b)&&validClip(c)&&!(outcode(a)&outcode(b)&outcode(c));}
inline Clip transform(Clip p,const float* m){return {p.x*m[0]+p.y*m[4]+p.z*m[8]+p.w*m[12],p.x*m[1]+p.y*m[5]+p.z*m[9]+p.w*m[13],p.x*m[2]+p.y*m[6]+p.z*m[10]+p.w*m[14],p.x*m[3]+p.y*m[7]+p.z*m[11]+p.w*m[15]};}
// Reject near/far-plane crossing triangles in the diagnostic, never divide by tiny W.
inline bool project(Clip p,Viewport v,Screen& out){
 if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(p.w)||p.w<=1e-4f||p.z<0||p.z>p.w||v.width<=0||v.height<=0)return false;
 float rw=1/p.w,x=p.x*rw,y=p.y*rw;if(std::abs(x)>32||std::abs(y)>32)return false;
 out={v.x+(x+1)*v.width*.5f-.5f,v.y+(1-y)*v.height*.5f-.5f,v.minZ+(v.maxZ-v.minZ)*p.z*rw,rw};return true;
}
inline MBVec3 portrait(MBVec3 p,MBVec3 origin){float x=p.x-origin.x,y=p.y-origin.y,z=p.z-origin.z;
 // A fixed isometric-ish camera independent of the WoW camera and world coordinates.
 return {(-x+y)*.70710678f,z*.9659258f+(x+y)*.1830127f,(x+y)*.6830127f-z*.258819f};}
}
