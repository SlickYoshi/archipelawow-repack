#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <string>

namespace Mario {
enum Tree : uint8_t { Brawler, Metal, PowerUps };
enum Effect : uint8_t { PunchPct, KickPct, BothPct, Speed, MeleeCap, ArmorPct, StaminaPct, Dodge, Threat, MetalArmor, MetalReduction, MetalCD, ReflectUnlock, ReflectCD, ReflectWard, ReflectCap, FirePct, IceUnlock, IcePct, HammerUnlock, HammerPct, FrogUnlock, SwimPct, RangedPct, FlowerCap, TauntUnlock, Count };
struct Talent { Tree tree; uint8_t tier, max; Effect effect; int value; const char* name; const char* detail; int prerequisite=-1; };
// IDs are stable, zero-based positions. Append only; do not reorder deployed data.
inline constexpr Talent talents[] = {
{Brawler,0,5,PunchPct,4,"Iron Fists","+4% punch damage per rank"},
{Brawler,0,5,KickPct,4,"Boot Camp","+4% kick damage per rank"},
{Brawler,1,5,BothPct,2,"Street Fighter","+2% physical ability damage per rank"},
{Brawler,1,3,KickPct,3,"Roundhouse Training","+3% kick damage per rank"},
{Brawler,2,5,Speed,1,"Quick Hands","Faster shared attack recovery per rank"},
{Brawler,2,3,PunchPct,3,"Precision Punch","+3% punch damage per rank"},
{Brawler,3,5,BothPct,2,"Body Conditioning","+2% physical ability damage per rank"},
{Brawler,3,2,KickPct,5,"Flying Heel","+5% kick damage per rank"},
{Brawler,4,5,PunchPct,3,"Power Punch","+3% punch damage per rank"},
{Brawler,4,3,BothPct,2,"Close Quarters","+2% physical ability damage per rank"},
{Brawler,5,5,KickPct,3,"Power Kick","+3% kick damage per rank"},
{Brawler,5,2,PunchPct,5,"Rapid Jab","+5% punch damage per rank"},
{Brawler,6,5,BothPct,2,"Championship Form","+2% physical ability damage per rank"},
{Brawler,7,5,BothPct,2,"Relentless","+2% physical ability damage per rank"},
{Brawler,8,5,KickPct,3,"Super Kick","+3% kick damage per rank"},
{Brawler,8,3,PunchPct,3,"Super Punch","+3% punch damage per rank"},
{Brawler,9,5,BothPct,2,"Mushroom Kingdom Champion","+2% physical ability damage per rank"},
{Brawler,10,1,MeleeCap,1,"Super Mario Combo","350 ms attack recovery; requires Quick Hands 5/5",4},
{Metal,0,5,ArmorPct,3,"Metal Skin","+3% armor per rank"},
{Metal,0,5,StaminaPct,2,"Heavyweight","+2% stamina per rank"},
{Metal,1,5,Dodge,1,"Steady Footwork","+1 percentage point dodge per rank"},
{Metal,1,3,Threat,5,"Guardian Presence","+5% threat per rank"},
{Metal,2,5,MetalArmor,6,"Polished Steel","Metal Cap +6% armor per rank"},
{Metal,2,1,TauntUnlock,1,"Hey! Over Here!","Unlock Taunt"},
{Metal,3,5,MetalReduction,2,"Reinforced Metal","Metal Cap -2% damage taken per rank"},
{Metal,3,3,StaminaPct,2,"Solid Core","+2% stamina per rank"},
{Metal,4,5,MetalCD,3,"Cap Mastery","Metal Cap cooldown -3 seconds per rank"},
{Metal,4,3,ArmorPct,3,"Hardened Alloy","+3% armor per rank"},
{Metal,5,5,MetalReduction,1,"Tempered Steel","Metal Cap -1% damage taken per rank"},
{Metal,5,3,Threat,5,"Unmoving Guardian","+5% threat per rank"},
{Metal,6,5,StaminaPct,1,"Living Metal","+1% stamina per rank"},
{Metal,6,1,ReflectUnlock,1,"Spell Reflect","Unlock Spell Reflect: one reflectable spell"},
{Metal,7,5,ReflectCD,2,"Quick Reflection","Spell Reflect cooldown -2 seconds per rank",31},
{Metal,7,3,ReflectWard,2,"Arcane Alloy","Metal Cap -2% magic damage taken per rank",31},
{Metal,8,5,ReflectWard,2,"Mirror Finish","Metal Cap -2% magic damage taken per rank",31},
{Metal,9,5,ReflectCD,1,"Perfect Reflection","Spell Reflect cooldown -1 second per rank",32},
{Metal,10,1,ReflectCap,1,"Mirror Metal","Reflect up to three eligible spells; requires Perfect Reflection 5/5",35},
{PowerUps,0,5,FirePct,4,"Fire Flower Training","+4% Fire Flower damage per rank"},
{PowerUps,0,5,RangedPct,2,"Power-Up Practice","+2% power-up damage per rank"},
{PowerUps,1,5,FirePct,3,"Hot Hands","+3% Fire Flower damage per rank"},
{PowerUps,1,1,IceUnlock,1,"Ice Flower","Unlock Ice Flower: frost damage and slow"},
{PowerUps,2,5,IcePct,4,"Frozen Flowers","+4% Ice Flower damage per rank",40},
{PowerUps,2,3,FirePct,3,"Flame Control","+3% Fire Flower damage per rank"},
{PowerUps,3,5,RangedPct,2,"Flower Mastery","+2% power-up damage per rank"},
{PowerUps,3,1,FrogUnlock,1,"Frog Suit","Unlock Frog Suit: swim speed and underwater breathing"},
{PowerUps,4,5,SwimPct,5,"Aquatic Acrobat","Frog Suit +5% swim speed per rank",44},
{PowerUps,4,5,FirePct,3,"Superheated Fire","+3% Fire Flower damage per rank"},
{PowerUps,5,1,HammerUnlock,1,"Hammer Bros. Suit","Unlock Hammer Suit and Hammer Toss"},
{PowerUps,5,5,RangedPct,2,"Power-Up Proficiency","+2% power-up damage per rank"},
{PowerUps,6,5,HammerPct,5,"Hammer Training","+5% Hammer Toss damage per rank",47},
{PowerUps,6,3,IcePct,4,"Bitter Cold","+4% Ice Flower damage per rank",40},
{PowerUps,7,5,FirePct,3,"Inferno","+3% Fire Flower damage per rank"},
{PowerUps,8,5,RangedPct,2,"Power-Up Specialist","+2% power-up damage per rank"},
{PowerUps,8,3,HammerPct,4,"Hammer Barrage","+4% Hammer Toss damage per rank",47},
{PowerUps,9,5,RangedPct,2,"Ultimate Power","+2% power-up damage per rank"},
{PowerUps,10,1,FlowerCap,1,"Power-Up Master","+15% Fire, Ice and Hammer damage; requires Ultimate Power 5/5",54}
};
inline constexpr size_t N = sizeof(talents)/sizeof(talents[0]);
using Build = std::array<uint8_t,N>;
inline unsigned Budget(unsigned level) { return level<10 ? 0 : std::min(71u,level-9); }
inline unsigned Spent(Build const& b) { unsigned n=0; for(auto r:b)n+=r; return n; }
inline unsigned TreeSpent(Build const& b, Tree t, unsigned below=11) { unsigned n=0; for(size_t i=0;i<N;++i)if(talents[i].tree==t && talents[i].tier<below)n+=b[i]; return n; }
inline bool Valid(Build const& b,unsigned level) {
 if(Spent(b)>Budget(level))return false;
 for(size_t i=0;i<N;++i)if(b[i]){auto const& t=talents[i]; if(b[i]>t.max || TreeSpent(b,t.tree,t.tier)<5u*t.tier || (t.prerequisite>=0 && b[t.prerequisite]!=talents[t.prerequisite].max))return false;}
 return true;
}
inline bool Buy(Build& b,size_t id,unsigned level) { if(id>=N || b[id]>=talents[id].max)return false; auto trial=b; ++trial[id]; if(!Valid(trial,level))return false; b=trial; return true; }
inline int Value(Build const& b, Effect e) { int n=0; for(size_t i=0;i<N;++i)if(talents[i].effect==e)n+=b[i]*talents[i].value; return n; }
inline unsigned SpeedStage(Build const& b) { return Value(b,MeleeCap)?6u:unsigned(Value(b,Speed)); }
inline constexpr unsigned recovery[]={1500,1300,1150,1000,850,700,350};
inline std::string Encode(Build const& b){std::string s;for(auto r:b)s+=char('0'+r);return s;}
inline bool Decode(std::string const& s,Build& b,unsigned level){if(s.size()!=N)return false;Build trial{};for(size_t i=0;i<N;++i){if(s[i]<'0'||s[i]>'5')return false;trial[i]=s[i]-'0';}if(!Valid(trial,level))return false;b=trial;return true;}
// Spell IDs must agree with tools/build_spell_dbc.py. No native spell IDs overwritten.
inline constexpr uint32_t Punch=90000,Kick=90010,Fire=90020,Ice=90021,Hammer=90022,HammerSuit=90023,Frog=90024,Taunt=90025,MetalBase=90030,ReflectBase=90040,Passive1=90080,Passive2=90081;
// 6 Metal cooldown variants, 16 Reflect cooldown values x 2 charge variants.
inline uint32_t MetalSpell(Build const& b){return MetalBase+Value(b,MetalCD)/3;}
inline uint32_t ReflectSpell(Build const& b){return 90100+Value(b,ReflectCD)+ (Value(b,ReflectCap)?16:0);}
inline bool IsAttack(uint32_t s){return (s>=Punch&&s<Punch+7)||(s>=Kick&&s<Kick+7)||s==Fire||s==Ice||s==Hammer;}
inline bool IsMetal(uint32_t s){return s>=MetalBase&&s<MetalBase+6;}
inline bool IsReflect(uint32_t s){return s>=90100&&s<90132;}
inline bool IsActive(uint32_t s){return IsAttack(s)||IsMetal(s)||IsReflect(s)||(s>=HammerSuit&&s<=Taunt);}
inline bool Allowed(Build const& b,uint32_t s){return s==Punch+SpeedStage(b)||s==Kick+SpeedStage(b)||s==Fire||s==MetalSpell(b)||(s==Ice&&Value(b,IceUnlock))||((s==Hammer||s==HammerSuit)&&Value(b,HammerUnlock))||(s==Frog&&Value(b,FrogUnlock))||(s==Taunt&&Value(b,TauntUnlock))||(s==ReflectSpell(b)&&Value(b,ReflectUnlock));}
inline int DamagePct(Build const& b,uint32_t s){if(s>=Punch&&s<Punch+7)return 100+Value(b,PunchPct)+Value(b,BothPct);if(s>=Kick&&s<Kick+7)return 100+Value(b,KickPct)+Value(b,BothPct);return 100+Value(b,RangedPct)+15*Value(b,FlowerCap)+Value(b,s==Fire?FirePct:s==Ice?IcePct:HammerPct);}
}
