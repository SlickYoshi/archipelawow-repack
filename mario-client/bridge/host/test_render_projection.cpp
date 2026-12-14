#include "render_projection.h"
#include <cassert>
#include <cmath>
#include <limits>
using namespace mario_render;
int main(){float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};Viewport v{10,20,800,600,0,1};Screen s{};
 assert(project(clip({0,0,.5f},m),v,s));assert(s.x==409.5f&&s.y==319.5f&&s.z==.5f&&s.rhw==1);
 assert(project(clip({1,1,0},m),v,s));assert(s.x==809.5f&&s.y==19.5f);
 m[12]=.5f;assert(project(clip({0,0,.5f},m),v,s));assert(s.x==609.5f);
 assert(!project({0,0,0,0},v,s));assert(!project({0,0,-1,1},v,s));assert(!project({0,0,2,1},v,s));assert(!project({0,0,0,-1},v,s));assert(!project({std::numeric_limits<float>::quiet_NaN(),0,0,1},v,s));
 assert(!potentiallyVisible({0,-2,.5f,1},{.2f,-1.2f,.5f,1},{-.2f,-1.1f,.5f,1}));
 assert(potentiallyVisible({0,-2,.5f,1},{.2f,0,.5f,1},{-.2f,-1.1f,.5f,1}));
 assert(!potentiallyVisible({0,0,-.5f,1},{.2f,0,-.1f,1},{-.2f,0,-.1f,1}));
 assert(potentiallyVisible({-2,0,.5f,1},{2,0,.5f,1},{0,2,.5f,1}));
 auto z=transform({1,2,3,1},m);assert(z.x==1.5f&&z.y==2&&z.z==3&&z.w==1);
 auto a=portrait({1001,2002,3003},{1000,2000,3000}),b=portrait({1,2,3},{0,0,0});assert(a.x==b.x&&a.y==b.y&&a.z==b.z);assert(portrait({0,0,2},{0,0,0}).y>0);
}
