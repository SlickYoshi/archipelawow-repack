#include "MarioPilotPolicy.h"
#include <cassert>
#include <limits>
#include <cstring>
using namespace mario_pilot;
int main(){MBState s{};s.position=center;s.local_health=0x880;s.facing=0;assert(validStep(center,s));auto check=[&](char const* reason){assert(!validStep(center,s));assert(std::strcmp(stepFailure(center,s),reason)==0);};s.position.x+=25;check("native position outside pilot boundary");s.position=center;s.position.x+=4;check("native displacement exceeds limit");s.position=center;s.velocity.x=91;check("native speed exceeds limit");s.velocity={};s.local_health=0xff;check("native health depleted");s.local_health=0x880;s.position.z=std::numeric_limits<float>::quiet_NaN();check("nonfinite native position");}
