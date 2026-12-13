#include "attack_policy.h"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"failed line "<<__LINE__<<"\n";return 1;}}while(0)
int main(){Mario::Build b{};CHECK(MarioMotion::ResolveMelee(b,80,MB_PUNCH)==Mario::Punch);CHECK(MarioMotion::ResolveMelee(b,80,MB_KICK)==Mario::Kick);CHECK(!MarioMotion::ResolveMelee(b,80,MB_GROUND_POUND));CHECK(!MarioMotion::ResolveMelee(b,80,999));CHECK(!MarioMotion::ResolveMelee(b,90,MB_PUNCH));b[0]=99;CHECK(!MarioMotion::ResolveMelee(b,80,MB_PUNCH));std::cout<<"server spell selection tests passed\n";}
