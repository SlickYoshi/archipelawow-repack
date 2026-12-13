#include "MarioGearPolicy.h"
#include <cassert>
#include <set>
#include <iostream>
using namespace MarioGear;
int main(){std::set<U> all;
 for(unsigned l=1;l<=80;++l)for(unsigned r=0;r<3;++r)for(unsigned t=0;t<(l==80?5:1);++t)for(unsigned i=0;i<Slots.size();++i){auto id=Entry(l,r,t,i);assert(Managed(id));assert(all.insert(id).second);assert(Slot(Slots[i]));if(l>1&&t==0)assert(ItemLevel(l,t)>=ItemLevel(l-1,t));}
 assert(all.size()==4032&&*all.begin()==Base&&*all.rbegin()==Limit-1);assert(!Managed(Base-1)&&!Managed(Limit));assert(!Slot(3)&&!Slot(17)&&!Slot(18));assert(Entry(50,1,4,0)==Entry(50,1,0,0));assert(ItemLevel(80,4)==277);
 std::set<unsigned> a;auto has=[&](unsigned id){return a.count(id)!=0;};assert(!Eligible(1,has));a={4519,4520};assert(!Eligible(1,has));a.insert(4521);assert(Eligible(1,has));assert(!Eligible(2,has));a.insert(3917);assert(Eligible(2,has));a.insert(4608);assert(Eligible(3,has));assert(!Eligible(4,has));a.insert(4636);assert(Eligible(4,has));assert(!Eligible(5,has));assert(!Valid(3,0)&&!Valid(0,5));std::cout<<"gear policy passed: 4032 IDs, level mapping and gates\n";}
