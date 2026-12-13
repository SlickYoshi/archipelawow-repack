#pragma once
// Included inside mod_mario.cpp's anonymous namespace, after Current/Say/CanEdit.
struct GearState { unsigned role=0, rank=0; uint32 elapsed=0; };
std::mutex gearMutex;
std::unordered_map<uint32,GearState> gearCache;
thread_local Player const* gearInternal=nullptr;
struct GearScope { Player const* old; explicit GearScope(Player const* p):old(gearInternal){gearInternal=p;} ~GearScope(){gearInternal=old;} };
bool GearEnabled(){return Enabled()&&sConfigMgr->GetOption<bool>("Mario.Gear.Enable",false);}
bool IsMarioGear(ItemTemplate const* t){return t&&MarioGear::Managed(t->ItemId)&&t->Name1.rfind("Mario ",0)==0;}
bool IsMarioGear(Item const* i){return i&&IsMarioGear(i->GetTemplate());}
std::optional<GearState> GearCurrent(Player const* p){std::lock_guard<std::mutex> guard(gearMutex);auto it=gearCache.find(Key(p));if(it==gearCache.end())return {};return it->second;}
void GearRemember(Player const* p,GearState s){std::lock_guard<std::mutex> guard(gearMutex);gearCache[Key(p)]=s;}
void GearForget(Player const* p){std::lock_guard<std::mutex> guard(gearMutex);gearCache.erase(Key(p));}
std::optional<GearState> GearLoad(Player const* p){auto r=CharacterDatabase.Query("SELECT `role`,`rank` FROM `mod_mario_gear` WHERE `guid`={}",Key(p));if(!r)return {};GearState s{(*r)[0].Get<uint8>(),(*r)[1].Get<uint8>(),0};return MarioGear::Valid(s.role,s.rank)?std::optional<GearState>(s):std::nullopt;}
bool GearSave(Player const* p,GearState s){if(!MarioGear::Valid(s.role,s.rank))return false;CharacterDatabase.DirectExecute("INSERT INTO `mod_mario_gear` (`guid`,`role`,`rank`) VALUES ({},{},{}) ON DUPLICATE KEY UPDATE `role`=VALUES(`role`),`rank`=VALUES(`rank`)",Key(p),s.role,s.rank);auto r=GearLoad(p);return r&&r->role==s.role&&r->rank==s.rank;}
bool GearSafe(Player* p){return p->IsInWorld()&&p->IsAlive()&&!p->IsInCombat()&&!p->InBattleground()&&!p->InArena()&&!p->IsBeingTeleported()&&!p->IsNonMeleeSpellCast(false)&&!p->HasUnitState(UNIT_STATE_STUNNED);}
bool GearTemplates(Player* p,GearState s){if(!MarioGear::Valid(s.role,s.rank)||p->getClass()!=CLASS_WARRIOR||p->GetLevel()>80)return false;for(unsigned i=0;i<MarioGear::Slots.size();++i){auto id=MarioGear::Entry(p->GetLevel(),s.role,s.rank,i);auto t=sObjectMgr->GetItemTemplate(id);auto d=sItemStore.LookupEntry(id);if(!IsMarioGear(t)||!d||d->ClassID!=t->Class||d->SubclassID!=t->SubClass||d->DisplayInfoID!=t->DisplayInfoID||d->InventoryType!=t->InventoryType||t->RequiredLevel!=p->GetLevel()||t->ItemLevel!=MarioGear::ItemLevel(p->GetLevel(),s.rank))return false;}return true;}
// Normal gear is never destroyed. Stow in bags using core inventory APIs, or stop safely.
bool GearStow(Player* p,uint8 slot){auto item=p->GetItemByPos(INVENTORY_SLOT_BAG_0,slot);if(!item||IsMarioGear(item))return true;uint16 pos=(uint16(INVENTORY_SLOT_BAG_0)<<8)|slot;ItemPosCountVec dest;if(p->CanUnequipItem(pos,false)!=EQUIP_ERR_OK||p->CanStoreItem(NULL_BAG,NULL_SLOT,dest,item,false)!=EQUIP_ERR_OK)return false;p->RemoveItem(INVENTORY_SLOT_BAG_0,slot,true);p->StoreItem(dest,item,true);return true;}
bool GearApply(Player* p,GearState s,bool report){
    if(!GearEnabled()||!Current(p)||!GearSafe(p))return false;
    if(!GearTemplates(p,s)){if(report)Say(p,"Gear unavailable: install matching SQL and Item.dbc, and use a Warrior carrier at level 1-80.");return false;}
    GearScope guard(p);
    bool changed=false;auto level=p->GetLevel();
    for(unsigned i=0;i<MarioGear::Slots.size();++i){auto old=p->GetItemByPos(INVENTORY_SLOT_BAG_0,MarioGear::Slots[i]);if(!old||old->GetEntry()!=MarioGear::Entry(level,s.role,s.rank,i))changed=true;}
    if(p->GetItemByPos(INVENTORY_SLOT_BAG_0,EQUIPMENT_SLOT_RANGED))changed=true;
    if(!changed)return true;
    // Test carrier: grant the standard fist proficiency only if needed. The shield skill is native to Warrior.
    if(!p->GetSkillValue(SKILL_FIST_WEAPONS)&&sSpellMgr->GetSpellInfo(15590))p->learnSpell(15590);
    if(!p->GetSkillValue(SKILL_FIST_WEAPONS)|| (s.role==1&&!p->GetSkillValue(SKILL_SHIELD))){if(report)Say(p,"Mario gear requires fist and shield proficiency on the Warrior test carrier.");return false;}
    auto health=p->GetHealth();
    // Stow the offhand first to safely handle any pre-existing two-handed weapon.
    if(!GearStow(p,EQUIPMENT_SLOT_OFFHAND)||!GearStow(p,EQUIPMENT_SLOT_MAINHAND)||!GearStow(p,EQUIPMENT_SLOT_RANGED)){if(report)Say(p,"Free bag space or remove restricted old equipment; nothing was deleted.");return false;}
    for(auto slot:MarioGear::Slots)if(!GearStow(p,slot)){if(report)Say(p,"Free bag space; normal gear was not deleted. Talk to the trainer again.");return false;}
    // Probe every replacement before destroying any generated item. No external gear is destroyed.
    for(unsigned i=0;i<MarioGear::Slots.size();++i){uint8 slot=MarioGear::Slots[i];uint32 id=MarioGear::Entry(level,s.role,s.rank,i);auto old=p->GetItemByPos(INVENTORY_SLOT_BAG_0,slot);if(old&&old->GetEntry()==id)continue;uint16 dest=0;if(p->CanEquipNewItem(slot,dest,id,old!=nullptr)!=EQUIP_ERR_OK||dest!=((uint16(INVENTORY_SLOT_BAG_0)<<8)|slot)){if(report)Say(p,"Cannot equip Mario item "+std::to_string(id)+"; check server data and proficiency.");return false;}}
    for(unsigned i=0;i<MarioGear::Slots.size();++i){uint8 slot=MarioGear::Slots[i];uint32 id=MarioGear::Entry(level,s.role,s.rank,i);auto old=p->GetItemByPos(INVENTORY_SLOT_BAG_0,slot);if(old&&old->GetEntry()==id)continue;if(old){if(!IsMarioGear(old))return false;p->DestroyItem(INVENTORY_SLOT_BAG_0,slot,true);}if(!p->EquipNewItem((uint16(INVENTORY_SLOT_BAG_0)<<8)|slot,id,true)){if(report)Say(p,"Gear refresh interrupted. Trainer can repair it.");return false;}}
    p->SetHealth(std::min(health,p->GetMaxHealth()));
    p->SaveToDB(false,false);
    if(report)Say(p,"Mario gear updated: "+std::string(MarioGear::Roles[s.role])+", item level "+std::to_string(MarioGear::ItemLevel(level,s.rank))+".");return true;
}
void GearInit(Player* p){GearForget(p);if(!GearEnabled()||!Current(p)||p->getClass()!=CLASS_WARRIOR)return;auto s=GearLoad(p);if(!s){auto old=CharacterDatabase.Query("SELECT `guid` FROM `mod_mario_gear` WHERE `guid`={}",Key(p));if(old||!GearSave(p,GearState{}))return;s=GearState{};}GearRemember(p,*s);GearApply(p,*s,true);}
void GearTick(Player* p,uint32 diff){if(!GearEnabled())return;std::optional<GearState> s;{std::lock_guard<std::mutex> guard(gearMutex);auto i=gearCache.find(Key(p));if(i==gearCache.end())return;i->second.elapsed+=std::min(diff,5000u);if(i->second.elapsed<5000)return;i->second.elapsed=0;s=i->second;}GearApply(p,*s,false);}
bool GearSelect(Player* p,unsigned role,bool upgrade){auto s=GearCurrent(p);if(!s||!CanEdit(p)||!GearSafe(p))return false;auto next=*s;if(upgrade){if(p->GetLevel()!=80||s->rank>=4||!MarioGear::Eligible(s->rank+1,[p](unsigned id){return p->HasAchieved(id);}))return false;++next.rank;}else{if(role>=3)return false;next.role=role;}if(!GearTemplates(p,next)||!GearSave(p,next))return false;GearRemember(p,next);if(!GearApply(p,next,true))Say(p,"Selection saved; gear will refresh when eligible or when you ask the trainer to repair it.");return true;}

// Maintenance only: while the gear feature is disabled, remove generated items from equipped slots.
bool GearRetire(Player* p){if(GearEnabled()||!GearSafe(p)||p->GetSession()->GetSecurity()<=SEC_PLAYER)return false;GearScope guard(p);for(auto slot:MarioGear::Slots){auto item=p->GetItemByPos(INVENTORY_SLOT_BAG_0,slot);if(IsMarioGear(item))p->DestroyItem(INVENTORY_SLOT_BAG_0,slot,true);}p->SaveToDB(false,false);return true;}
