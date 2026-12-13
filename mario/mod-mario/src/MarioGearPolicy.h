#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
namespace MarioGear {
using U=uint32_t;
inline constexpr U Base=910000, Limit=914032;
inline constexpr std::array<unsigned,16> Slots={0,1,2,4,5,6,7,8,9,10,11,12,13,14,15,16};
inline constexpr std::array<unsigned,5> Ilvl={200,232,245,264,277};
inline constexpr std::array<const char*,3> Roles={"Brawler (Retribution)","Metal Cap (Protection)","Power-Ups (Arcane)"};
inline constexpr bool Valid(unsigned role,unsigned rank){return role<3&&rank<5;}
inline constexpr bool Managed(U id){return id>=Base&&id<Limit;}
inline constexpr bool Slot(unsigned slot){for(auto s:Slots)if(s==slot)return true;return false;}
inline constexpr unsigned Stage(unsigned level,unsigned rank){return level<80?std::clamp(level,1u,79u)-1:79+rank;}
inline constexpr U Entry(unsigned level,unsigned role,unsigned rank,unsigned index){return Base+(Stage(level,rank)*3+role)*16+index;}
inline constexpr unsigned ItemLevel(unsigned level,unsigned rank){return level<80?std::max(1u,(level*200u)/80u):Ilvl[rank];}
template<class Has> bool Eligible(unsigned next,Has has){switch(next){case 1:return has(4519)&&has(4520)&&has(4521);case 2:return has(3917)||has(3916);case 3:return has(4532)||has(4608);case 4:return has(4636)||has(4637);default:return false;}}
inline constexpr std::array<const char*,5> Gates={"Automatic at level 80","Complete all three Heroic Frozen Halls dungeons","Complete Trial of the Crusader (10/25)","Complete Icecrown Citadel (10/25)","Complete Heroic Icecrown Citadel (10/25)"};
}
