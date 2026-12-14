#include "physics_driver.h"
#include <cassert>
#include <iostream>
using namespace mario_physics;
int main(){Driver d;MCFrame f{};f.active=1;MBUpdate u{};f.motion.stick_y=1;u.state.velocity={7,0,0};assert(!d.step(f,u,0,.033f,false,true).forward);f.motion.stick_y=0;d.step(f,u,0,.033f,false,true);f.motion.stick_y=1;
 assert(d.step(f,u,0,.033f,false,true).forward);auto a=d.step(f,u,-1,.033f,false,true);assert(a.left&&!a.right&&!a.forward);a=d.step(f,u,1,.033f,false,true);assert(a.right&&!a.left&&!a.forward);
 for(int i=0;i<360;++i){float yaw=i*pi/180;u.state.velocity={7*std::cos(yaw),7*std::sin(yaw),0};assert(d.step(f,u,yaw,.033f,false,true).forward);}
 f.motion.jump=1;assert(d.step(f,u,0,.033f,false,true).jump);assert(!d.step(f,u,0,.033f,false,true).jump);f.motion.jump=0;d.step(f,u,0,.033f,false,true);f.motion.jump=1;assert(!d.step(f,u,0,.033f,true,true).jump);
 f.motion.jump=0;u.event_count=2;u.events[0].kind=MB_PUNCH;u.events[0].tick=8;u.events[1].kind=MB_KICK;u.events[1].tick=9;assert(d.step(f,u,0,.033f,false,true).attack==MB_PUNCH);assert(!d.step(f,u,0,.033f,false,true).attack);
 f.motion.stick_y=0;u.event_count=0;u.state.velocity={7,0,0};for(int i=0;i<8;++i)a=d.step(f,u,0,.033f,false,true);assert(!a.forward);assert(!d.step(f,u,0,.033f,false,false).forward);assert(!d.armed);
 for(unsigned i=0;i<7;++i){assert(isMeleeSpell(MB_PUNCH,90000+i));assert(isMeleeSpell(MB_KICK,90010+i));assert(!isMeleeSpell(MB_KICK,90000+i));}assert(!isMeleeSpell(MB_GROUND_POUND,90000));assert(!isMeleeSpell(MB_PUNCH,90007));float view[16]{};view[6]=1;assert(std::abs(cameraHeading(view,0)-pi/2)<.001f);std::cout<<"Physics adapter: steering sweep, coast, jump edges, impact deduplication, spell whitelist, focus reset passed\n";}
