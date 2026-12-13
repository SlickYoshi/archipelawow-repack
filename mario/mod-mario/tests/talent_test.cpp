#include "MarioTalents.h"
#include <cassert>
#include <iostream>
using namespace Mario;
int main(){
 assert(N==56);assert(Budget(1)==0&&Budget(9)==0&&Budget(10)==1&&Budget(80)==71&&Budget(90)==71);
 Build b{};assert(!Buy(b,0,9));assert(Buy(b,0,10));assert(!Buy(b,1,10));assert(!Buy(b,17,80));
 assert(!Buy(b,N,80));assert(!Decode("broken",b,80));assert(b[0]==1);
 // exact 51-point builds: enumerate valid purchases toward each cap, preserving prerequisite chain.
 for(auto tree:{Brawler,Metal,PowerUps}){
  Build x{};size_t cap=0;for(size_t i=0;i<N;i++)if(talents[i].tree==tree&&talents[i].tier==10)cap=i;
  // start with prerequisite chain, filling tiers with the first available legal ranks up to 50.
  for(unsigned tier=0;tier<10;++tier){
   // At each tier spend exactly five points except where necessary to fit required unlocks.
   // Prerequisites in this catalogue are at most one 5-point node per tier; powerups/tank unlocks are prioritized.
   for(size_t i=0;i<N;i++)if(talents[i].tree==tree&&talents[i].tier==tier){
    bool needed=false;for(size_t j=0;j<N;j++)if(talents[j].tree==tree&&talents[j].prerequisite==int(i))needed=true;
    if(needed)while(Buy(x,i,80)){}
   }
   for(size_t i=0;i<N && TreeSpent(x,tree)<5*(tier+1);++i)if(talents[i].tree==tree&&talents[i].tier<=tier)while(TreeSpent(x,tree)<5*(tier+1)&&Buy(x,i,80)){}
  }
  assert(TreeSpent(x,tree)==50);assert(Buy(x,cap,80));assert(Spent(x)==51);assert(!Buy(x,cap,80));
  Build y{};assert(Decode(Encode(x),y,80)&&x==y);assert(!Decode(Encode(x),y,10));
  if(tree==Brawler){assert(SpeedStage(x)==6);assert(Allowed(x,Punch+6));assert(!Allowed(x,Punch));assert(DamagePct(x,Kick+6)>100);}
  if(tree==Metal){assert(Value(x,ReflectCD)==15);assert(ReflectSpell(x)==90131);assert(Allowed(x,ReflectSpell(x)));}
  if(tree==PowerUps){assert(Allowed(x,Ice)&&Allowed(x,Hammer)&&Allowed(x,Frog));assert(Value(x,FlowerCap)==1);}
  std::cout<<"Tree "<<unsigned(tree)<<" capstone reachable at "<<Spent(x)<<" points\n";
 }
 Build z{};for(size_t i=0;i<N;i++)while(Buy(z,i,80)){}assert(Spent(z)==71);assert(!Buy(z,37,80));
 std::cout<<"PASS: budget, prerequisites, 51-point capstones, persistence encoding, spell selection, max ranks.\n";
}
