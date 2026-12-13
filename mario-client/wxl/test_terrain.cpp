#include "terrain_patch.h"
#include <cassert>
#include <limits>
#include <iostream>
int main(){using namespace mario_test; MBVec3 c{1234,-3000,50};Grid g;for(auto& h:g)h={50,true};auto t=triangulate(c,g);assert(t.size()==288);for(auto& f:t){auto a=f.v[0],b=f.v[1],d=f.v[2];assert((b.x-a.x)*(d.y-a.y)-(b.y-a.y)*(d.x-a.x)>0);assert(std::abs(a.x-c.x)<=Radius);}
 g[6*Side+6].valid=false;assert(triangulate(c,g).size()==282);g[6*Side+6]={100,true};assert(triangulate(c,g).size()==282);g[6*Side+6]={std::numeric_limits<float>::quiet_NaN(),true};assert(triangulate(c,g).size()==282);assert(within(c,c));assert(!within(c,{1244,-3000,50}));assert(!within(c,{1234,-3000,42}));std::cout<<"PASS terrain sample meshing, winding, holes, discontinuities, bounds\n";}
