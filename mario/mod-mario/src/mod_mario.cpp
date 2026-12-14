#include "MarioTalents.h"
#include "MarioGearPolicy.h"
#include "Item.h"
#include "ObjectMgr.h"
#include "DBCStores.h"
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedGossip.h"
#include "DatabaseEnv.h"
#include "Config.h"
#include "WorldSession.h"
#include "Chat.h"
#include "SpellScript.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <mutex>
#include <unordered_map>
#include <optional>
#include <cmath>

namespace {
using namespace Mario;
std::mutex cacheMutex;
std::unordered_map<uint32,Build> cache;
uint32 Key(Player const* p) { return p->GetGUID().GetCounter(); }
bool Enabled() { return sConfigMgr->GetOption<bool>("Mario.Enable",false); }
std::optional<Build> Current(Player const* p) {
    if(!p || !Enabled()) return {};
    std::lock_guard<std::mutex> guard(cacheMutex);
    auto it=cache.find(Key(p));
    if(it==cache.end() || !Valid(it->second,p->GetLevel()))return {};
    return it->second;
}
void Remember(Player const* p,Build const& b) { std::lock_guard<std::mutex> guard(cacheMutex); cache[Key(p)]=b; }
void Forget(Player const* p) { std::lock_guard<std::mutex> guard(cacheMutex); cache.erase(Key(p)); }
std::optional<Build> Load(Player const* p) {
    auto result=CharacterDatabase.Query("SELECT `ranks` FROM `mod_mario_build` WHERE `guid` = {}",Key(p));
    Build b{}; if(result && Decode((*result)[0].Get<std::string>(),b,p->GetLevel()))return b;
    return {};
}
bool Save(Player const* p,Build const& b) {
    // Inputs are fixed-length numeric ranks and an integer character GUID. Synchronous readback prevents memory-only purchases.
    CharacterDatabase.DirectExecute("INSERT INTO `mod_mario_build` (`guid`,`ranks`) VALUES ({},'{}') ON DUPLICATE KEY UPDATE `ranks`=VALUES(`ranks`)",Key(p),Encode(b));
    auto saved=Load(p); return saved && *saved==b;
}
void Say(Player* p,std::string const& text){ ChatHandler(p->GetSession()).SendSysMessage(text.c_str()); }
bool AssetsReady(){for(uint32 id=90000;id<=90131;++id)if((IsActive(id)||id==Passive1||id==Passive2)&&!sSpellMgr->GetSpellInfo(id))return false;return true;}
void ClearForms(Player* p,uint32 except=0) {
    for(uint32 i=MetalBase;i<MetalBase+6;++i)if(i!=except)p->RemoveAurasDueToSpell(i);
    if(except!=HammerSuit)p->RemoveAurasDueToSpell(HammerSuit);
    if(except!=Frog)p->RemoveAurasDueToSpell(Frog);
}
void Sync(Player* p) {
    auto b=Current(p);
    for(uint32 id=90000;id<=90131;++id){
        if(!IsActive(id))continue;
        if(b && Allowed(*b,id) && sSpellMgr->GetSpellInfo(id)){if(!p->HasSpell(id))p->learnSpell(id);}
        else {if(p->HasSpell(id))p->removeSpell(id,SPEC_MASK_ALL,false);p->RemoveAurasDueToSpell(id);}
    }
    p->RemoveAurasDueToSpell(Passive1); p->RemoveAurasDueToSpell(Passive2);
    if(b && p->IsAlive() && AssetsReady()){
        if(Value(*b,ArmorPct)||Value(*b,StaminaPct)||Value(*b,Dodge))p->CastSpell(p,Passive1,true);
        if(Value(*b,Threat))p->CastSpell(p,Passive2,true);
    }
}
bool CanEdit(Player* p){
    if(!p->IsAlive()||p->IsInCombat())return false;
    for(uint32 id=90000;id<=90131;++id)if(IsActive(id)&&(p->HasAura(id)||p->HasSpellCooldown(id)))return false;
    return true;
}
#include "MarioGearRuntime.h"
class MarioPlayer : public PlayerScript {
public:
    MarioPlayer():PlayerScript("MarioPlayer"){}
    void OnPlayerLogin(Player* p) override {
        Forget(p); GearForget(p);
        if(!AssetsReady())return;
        auto row=CharacterDatabase.Query("SELECT `guid` FROM `mod_mario_build` WHERE `guid`={}",Key(p));
        if(!row)return;
        if(Enabled())if(auto b=Load(p))Remember(p,*b);
        ClearForms(p);
        for(uint32 id=90100;id<90132;++id)p->RemoveAurasDueToSpell(id);
        Sync(p); GearInit(p);
    }
    void OnPlayerLogout(Player* p) override {Forget(p); GearForget(p);}
    void OnPlayerLevelChanged(Player* p,uint8) override {if(Enabled() && AssetsReady()) {std::optional<Build> b; {std::lock_guard<std::mutex> lock(cacheMutex);auto it=cache.find(Key(p));if(it!=cache.end())b=it->second;}if(b){Sync(p);if(auto g=GearCurrent(p))GearApply(p,*g,false);}}}
    void OnPlayerAfterSpecSlotChanged(Player* p,uint8) override {if(Current(p)) Sync(p);}
    void OnPlayerResurrect(Player* p, float, bool&) override {if(Current(p)) Sync(p);}
    void OnPlayerUpdate(Player* p,uint32 diff) override {GearTick(p,diff);}
    bool OnPlayerCanEquipItem(Player* p,uint8 slot,uint16&,Item* it,bool,bool loading) override {
        if(!loading||gearInternal==p)return true;
        if(IsMarioGear(it))return false;
        return !GearEnabled()||!GearCurrent(p)||(!MarioGear::Slot(slot)&&slot!=EQUIPMENT_SLOT_RANGED&&slot!=NULL_SLOT);
    }
    bool OnPlayerCanUnequipItem(Player* p,uint16 pos,bool) override {if(gearInternal==p)return true;return !IsMarioGear(p->GetItemByPos(pos));}
    bool OnPlayerCanSellItem(Player*,Item* it,Creature*) override {return !IsMarioGear(it);}
    bool OnPlayerCanSetTradeItem(Player*,Item* it,uint8) override {return !IsMarioGear(it);}
    bool OnPlayerCanSendMail(Player*,ObjectGuid,ObjectGuid,std::string&,std::string&,uint32,uint32,Item* it) override {return !IsMarioGear(it);}
    void OnPlayerDelete(ObjectGuid guid,uint32) override {CharacterDatabase.Execute("DELETE FROM `mod_mario_gear` WHERE `guid`={}",guid.GetCounter());}
    bool OnPlayerCanLearnTalent(Player* p,TalentEntry const*,uint32) override {return !Current(p).has_value();}
};
class npc_mario_trainer : public CreatureScript {
public:
    npc_mario_trainer():CreatureScript("npc_mario_trainer"){}
    static void Option(Player* p,std::string const& s,uint32 action){AddGossipItemFor(p,GOSSIP_ICON_CHAT,s,GOSSIP_SENDER_MAIN,action);}
    static void Root(Player* p,Creature* c){
        ClearGossipMenuFor(p);
        if(!Enabled()||!AssetsReady()){Say(p,"Mario is disabled or the custom Spell.dbc is missing.");CloseGossipMenuFor(p);return;}
        if(auto b=Current(p)){
            Option(p,"Brawler (physical DPS) - "+std::to_string(TreeSpent(*b,Brawler)),10);
            Option(p,"Metal Cap (tank) - "+std::to_string(TreeSpent(*b,Metal)),11);
            Option(p,"Power-Ups (ranged DPS) - "+std::to_string(TreeSpent(*b,PowerUps)),12);
            Option(p,"Reset Mario talents (confirmation)",20);
            if(GearEnabled()&&p->getClass()==CLASS_WARRIOR)Option(p,"Heirloom gear and specialization focus",30);
            else if(!GearEnabled()&&p->GetSession()->GetSecurity()>SEC_PLAYER)Option(p,"Maintenance: remove equipped Mario gear (confirmation)",36);
            Say(p,"Mario talent points: "+std::to_string(Budget(p->GetLevel())-Spent(*b))+" available.");
        }else if(sConfigMgr->GetOption<bool>("Mario.PublicEnrollment",false)||p->GetSession()->GetSecurity()>SEC_PLAYER)Option(p,"Enroll in Mario prototype",1);
        else Say(p,"Enrollment is restricted to test administrators.");
        SendGossipMenuFor(p,1,c->GetGUID());
    }
    static void TreeMenu(Player* p,Creature* c,Tree tree){
        auto b=Current(p);if(!b){Root(p,c);return;}
        ClearGossipMenuFor(p);
        for(size_t i=0;i<N;++i){auto const& t=talents[i];if(t.tree!=tree)continue;
            auto trial=*b;bool can=Buy(trial,i,p->GetLevel());
            Option(p,"T"+std::to_string(t.tier+1)+" "+t.name+" ["+std::to_string((*b)[i])+"/"+std::to_string(t.max)+"]"+(can?" +":""),100+uint32(i));
        }
        Option(p,"Back",2);SendGossipMenuFor(p,1,c->GetGUID());
    }
    bool OnGossipHello(Player* p,Creature* c) override {Root(p,c);return true;}
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override {
        if(sender!=GOSSIP_SENDER_MAIN||!Enabled()||!AssetsReady()){CloseGossipMenuFor(p);return true;}
        if(action==1){
            if(!Current(p)&&CanEdit(p)&&(!GearEnabled()||p->getClass()==CLASS_WARRIOR)&&(sConfigMgr->GetOption<bool>("Mario.PublicEnrollment",false)||p->GetSession()->GetSecurity()>SEC_PLAYER)){
                // Do not overwrite an existing saved build that could not be loaded (e.g. downleveled).
                auto old=CharacterDatabase.Query("SELECT `guid` FROM `mod_mario_build` WHERE `guid`={}",Key(p));
                Build b{};if(!old&&Save(p,b)){Remember(p,b);Sync(p);GearInit(p);Say(p,"Mario abilities learned. Use the spellbook and this trainer.");}
            }
            Root(p,c);return true;
        }
        auto b=Current(p);if(!b){Root(p,c);return true;}
        if(action==36&&!GearEnabled()&&p->GetSession()->GetSecurity()>SEC_PLAYER){ClearGossipMenuFor(p);Option(p,"Confirm removal of generated Mario gear only",37);Option(p,"Cancel",2);SendGossipMenuFor(p,1,c->GetGUID());return true;}
        if(action==37){if(GearRetire(p))Say(p,"Generated equipped gear removed; your normal equipment and upgrade rank were preserved.");else Say(p,"Maintenance unavailable.");Root(p,c);return true;}
        if(action>=30&&action<=35){
            if(!GearEnabled()||p->getClass()!=CLASS_WARRIOR){Root(p,c);return true;}
            if(!GearCurrent(p))GearInit(p);
            if(action>=31&&action<=33){if(!GearSelect(p,action-31,false))Say(p,"Gear focus change unavailable while busy or on cooldown.");}
            if(action==34&&!GearSelect(p,0,true))Say(p,"Next upgrade requirements not met, or you are busy.");
            if(action==35){if(auto g=GearCurrent(p))GearApply(p,*g,true);}
            ClearGossipMenuFor(p);
            if(auto g=GearCurrent(p)){
                Say(p,"Current focus: "+std::string(MarioGear::Roles[g->role])+"; item level "+std::to_string(MarioGear::ItemLevel(p->GetLevel(),g->rank)));
                for(unsigned i=0;i<3;++i)Option(p,"Equip "+std::string(MarioGear::Roles[i]),31+i);
                if(p->GetLevel()==80&&g->rank<4)Option(p,"Upgrade to iLvl "+std::to_string(MarioGear::Ilvl[g->rank+1])+": "+MarioGear::Gates[g->rank+1],34);
                Option(p,"Refresh / repair heirloom loadout",35);
            }
            Option(p,"Back",2);SendGossipMenuFor(p,1,c->GetGUID());return true;
        }
        if(action>=10&&action<=12){TreeMenu(p,c,Tree(action-10));return true;}
        if(action==20){ClearGossipMenuFor(p);Option(p,"Confirm: reset all Mario talents",21);Option(p,"Cancel",2);SendGossipMenuFor(p,1,c->GetGUID());return true;}
        if(action==21){Build empty{};if(CanEdit(p)&&Save(p,empty)){Remember(p,empty);Sync(p);Say(p,"Mario talents reset.");}else Say(p,"Cannot reset while dead, in combat, or a Mario ability is active/on cooldown.");Root(p,c);return true;}
        if(action>=100&&action<100+N){size_t i=action-100;auto const& t=talents[i];Say(p,std::string(t.name)+": "+t.detail);
            if(CanEdit(p)&&Buy(*b,i,p->GetLevel())&&Save(p,*b)){Remember(p,*b);Sync(p);Say(p,"Talent rank learned.");}else Say(p,"Rank unavailable, active cooldown, or database write failed.");
            TreeMenu(p,c,t.tree);return true;
        }
        Root(p,c);return true;
    }
};
class spell_mario_active : public SpellScript {
    PrepareSpellScript(spell_mario_active);
    SpellCastResult Check(){
        auto p=GetCaster()->ToPlayer();auto b=Current(p);uint32 id=GetSpellInfo()->Id;
        if(!b||!Allowed(*b,id)||!p->HasSpell(id))return SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW;
        if(id==Hammer&&!p->HasAura(HammerSuit))return SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW;
        return SPELL_CAST_OK;
    }
    void After(){auto p=GetCaster()->ToPlayer();if(!p)return;uint32 id=GetSpellInfo()->Id;if(IsMetal(id)||id==Frog||id==HammerSuit)ClearForms(p,id);}
    void Register() override {OnCheckCast+=SpellCheckCastFn(spell_mario_active::Check);AfterCast+=SpellCastFn(spell_mario_active::After);}
};
class spell_mario_damage : public SpellScript {
    PrepareSpellScript(spell_mario_damage);
    void Hit(){
        auto p=GetCaster()->ToPlayer();auto b=Current(p);uint32 id=GetSpellInfo()->Id;if(!b||!Allowed(*b,id)){SetHitDamage(0);return;}
        double lv=p->GetLevel();bool melee=id<90020;double ap=std::max(0.0,double(p->GetTotalAttackPowerValue(BASE_ATTACK)));
        double sp=std::max(0.0,double(p->SpellBaseDamageBonusDone(id==Ice?SPELL_SCHOOL_MASK_FROST:SPELL_SCHOOL_MASK_FIRE)));
        double damage=melee?(5+lv*(id>=Kick?4.8:4.0)+ap*(id>=Kick?0.22:0.18)):(8+lv*5.5+(id==Hammer?ap*0.28:sp*0.45));
        if(melee)damage*=0.55+0.45*recovery[SpeedStage(*b)]/1500.0;
        damage*=DamagePct(*b,id)/100.0;
        SetHitDamage(int32(std::clamp(damage,1.0,1000000.0)));
    }
    void Register() override {OnHit+=SpellHitFn(spell_mario_damage::Hit);}
};
class spell_mario_metal_aura : public AuraScript {
    PrepareAuraScript(spell_mario_metal_aura);
    void Armor(AuraEffect const*,int32& a,bool&){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);a=b?50+Value(*b,MetalArmor):0;}
    void Reduction(AuraEffect const*,int32& a,bool&){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);a=b?-20-Value(*b,MetalReduction):0;}
    void Ward(AuraEffect const*,int32& a,bool&){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);a=b?-Value(*b,ReflectWard):0;}
    void Register() override {
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_metal_aura::Armor,EFFECT_0,SPELL_AURA_MOD_RESISTANCE_PCT);
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_metal_aura::Reduction,EFFECT_1,SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN);
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_metal_aura::Ward,EFFECT_2,SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN);
    }
};
class spell_mario_defense_aura : public AuraScript {
    PrepareAuraScript(spell_mario_defense_aura);
    int Stat(Effect e){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);return b?Value(*b,e):0;}
    void Armor(AuraEffect const*,int32& a,bool&){a=Stat(ArmorPct);}
    void Stamina(AuraEffect const*,int32& a,bool&){a=Stat(StaminaPct);}
    void DodgePct(AuraEffect const*,int32& a,bool&){a=Stat(Dodge);}
    void Register() override {
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_defense_aura::Armor,EFFECT_0,SPELL_AURA_MOD_RESISTANCE_PCT);
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_defense_aura::Stamina,EFFECT_1,SPELL_AURA_MOD_PERCENT_STAT);
        DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_defense_aura::DodgePct,EFFECT_2,SPELL_AURA_MOD_DODGE_PERCENT);
    }
};
class spell_mario_threat_aura : public AuraScript {
    PrepareAuraScript(spell_mario_threat_aura);
    void ThreatPct(AuraEffect const*,int32& a,bool&){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);a=b?Value(*b,Threat):0;}
    void Register() override {DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_threat_aura::ThreatPct,EFFECT_0,SPELL_AURA_MOD_THREAT);}
};
class spell_mario_frog_aura : public AuraScript {
    PrepareAuraScript(spell_mario_frog_aura);
    void Swim(AuraEffect const*,int32& a,bool&){auto b=Current(GetCaster()?GetCaster()->ToPlayer():nullptr);a=b?50+Value(*b,SwimPct):0;}
    void Register() override {DoEffectCalcAmount+=AuraEffectCalcAmountFn(spell_mario_frog_aura::Swim,EFFECT_0,SPELL_AURA_MOD_INCREASE_SWIM_SPEED);}
};
}
void AddMarioScripts(){
    new MarioPlayer();new npc_mario_trainer();
    RegisterSpellScript(spell_mario_active);RegisterSpellScript(spell_mario_damage);
    RegisterSpellScript(spell_mario_metal_aura);RegisterSpellScript(spell_mario_defense_aura);
    RegisterSpellScript(spell_mario_threat_aura);RegisterSpellScript(spell_mario_frog_aura);
}

// Physics pilot may only operate on an already enrolled Mario character.
bool MarioPhysicsEligible(Player const* p){return Current(p).has_value() && GearCurrent(p).has_value();}
