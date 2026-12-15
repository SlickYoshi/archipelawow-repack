// SPDX-License-Identifier: GPL-3.0-or-later
// Experimental single-player server-authoritative static-collision pilot.
#include "ScriptMgr.h"
#include "Player.h"
#include "Item.h"
#include "WorldSession.h"
#include "WorldPacket.h"
#include "Opcodes.h"
#include "Chat.h"
#include "Config.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "Log.h"
#include <openssl/sha.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <array>
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef MB_OK
#undef MB_OK
#endif
#else
#include <dlfcn.h>
#endif
#include "MarioPilotPolicy.h"
extern bool MarioPhysicsEligible(Player const*);
namespace {
using namespace mario_pilot;
using Clock=std::chrono::steady_clock;
struct Runtime {
#ifdef _WIN32
 HMODULE sm=nullptr, bridge=nullptr;
#else
 void* sm=nullptr;void* bridge=nullptr;
#endif
 decltype(&mb_abi_version) abi=nullptr;decltype(&mb_open) open=nullptr;decltype(&mb_close) close=nullptr;decltype(&mb_update) update=nullptr;
 bool ready=false;
 template<class T> bool bind(T& fn,const char* name){
#ifdef _WIN32
  fn=reinterpret_cast<T>(GetProcAddress(bridge,name));
#else
  fn=reinterpret_cast<T>(dlsym(bridge,name));
#endif
  return fn!=nullptr;
 }
 bool load(std::filesystem::path const& dir){if(ready)return true;
#ifdef _WIN32
  if(!sm)sm=LoadLibraryExW((dir/L"sm64.dll").c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
  if(sm&&!bridge)bridge=LoadLibraryExW((dir/L"libmario_bridge.dll").c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
#else
  if(!sm)sm=dlopen((dir/"libsm64.so").c_str(),RTLD_NOW|RTLD_GLOBAL);
  if(sm&&!bridge)bridge=dlopen((dir/"libmario_bridge.so").c_str(),RTLD_NOW|RTLD_LOCAL);
#endif
  ready=bridge&&bind(abi,"mb_abi_version")&&bind(open,"mb_open")&&bind(close,"mb_close")&&bind(update,"mb_update")&&abi()==MB_ABI_VERSION;return ready;
 }
} rt;
struct Pilot { WorldSession* owner=nullptr; ObjectGuid guid{}; WorldSession* pending=nullptr; ObjectGuid pendingGuid{}; bool stop=false; unsigned instance=0; Mailbox mailbox{}; Clock::time_point seen{},lastInput{}; MBState state{}; float accumulated=0; bool simulated=false; uint32_t reportedAction=0; } pilot;
std::mutex mutex;
MBVec3 pos(Player const* p){return {p->GetPositionX(),p->GetPositionY(),p->GetPositionZ()};}
bool configured(){return sConfigMgr->GetOption<bool>("Mario.Physics.Enable",false);}
bool eligible(Player const* p){
 if(!p||!configured()||!p->GetSession()||p->GetSession()->GetSecurity()<=SEC_PLAYER||!MarioPhysicsEligible(p))return false;
 auto item=p->GetItemByPos(INVENTORY_SLOT_BAG_0,EQUIPMENT_SLOT_MAINHAND);
 return item&&isWeapon(item->GetEntry())&&p->IsInWorld()&&p->IsAlive()&&!p->IsBeingTeleported()&&!p->IsInCombat()&&!p->IsMounted()&&!p->IsInFlight()&&!p->IsFlying()&&!p->GetDirectTransport()&&!p->GetVehicle()&&!p->IsInWater()&&static_cast<Unit*>(p->m_mover)==p&&!p->HasUnitState(UNIT_STATE_ROOT|UNIT_STATE_STUNNED|UNIT_STATE_FLEEING|UNIT_STATE_CONFUSED|UNIT_STATE_CHARMED|UNIT_STATE_POSSESSED|UNIT_STATE_CASTING|UNIT_STATE_CHARGING|UNIT_STATE_JUMPING)&&p->GetMapId()==map&&inside(pos(p));
}
void say(Player* p,std::string const& text){ChatHandler(p->GetSession()).SendSysMessage(text.c_str());}
void reply(Player* p,std::string const& status){WorldPacket data;ChatHandler::BuildChatPacket(data,CHAT_MSG_WHISPER,LANG_ADDON,p,p,std::string(prefix)+status);p->SendDirectMessage(&data);}
void stop(Player* p,const char* reason,bool nativeRestore=true){
 if(pilot.owner!=p->GetSession()||pilot.guid!=p->GetGUID())return;
 // Only interrupt our own active session, never ordinary player motion on another character.
 rt.close();pilot=Pilot{};
 if(nativeRestore&&p->IsInWorld()&&!p->IsBeingTeleported()){
   // An external knockback/CC may own the spline now; do not interrupt it.
   if(!p->HasUnitState(UNIT_STATE_CHARGING|UNIT_STATE_JUMPING|UNIT_STATE_FLEEING|UNIT_STATE_CONFUSED|UNIT_STATE_CHARMED|UNIT_STATE_POSSESSED))Movement::MoveSplineInit(p).Stop();
   p->SetFallInformation(0,p->GetPositionZ());p->SetClientControl(p,true,true);
 }
 reply(p,std::string("OFF ")+reason);say(p,std::string("Mario physics pilot stopped: ")+reason);LOG_INFO("module","Mario physics pilot stopped: {}",reason);
}
bool romRead(std::filesystem::path const& path,std::vector<uint8_t>& bytes){std::ifstream in(path,std::ios::binary|std::ios::ate);if(!in||in.tellg()!=8388608)return false;bytes.resize(8388608);in.seekg(0);if(!in.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return false;unsigned char hash[SHA_DIGEST_LENGTH]{};static const unsigned char expected[]={0x9b,0xef,0x11,0x28,0x71,0x7f,0x95,0x81,0x71,0xa4,0xaf,0xac,0x3e,0xd7,0x8e,0xe2,0xbb,0x4e,0x86,0xce};return SHA1(bytes.data(),bytes.size(),hash)&&!std::memcmp(hash,expected,sizeof(expected));}
void begin(Player* p){
 auto deny=[&](const char* reason){reply(p,std::string("OFF ")+reason);say(p,std::string("Mario physics pilot refused: ")+reason);};
 if(pilot.owner){deny("busy");return;}
 if(!eligible(p)||p->IsFalling()||!p->movespline->Finalized()||distance(pos(p),center)>3.f){deny("requires enrolled admin at Stratholme test start, alive and out of combat");return;}
 try {
  auto dir=std::filesystem::absolute(sConfigMgr->GetOption<std::string>("Mario.Physics.AssetDir","MarioPhysics"));
  std::vector<uint8_t> rom;std::vector<MBTriangle> tris;
  std::ifstream mesh(dir/"mario-collision.obj",std::ios::binary|std::ios::ate);
  if(!mesh||mesh.tellg()<=0||mesh.tellg()>4*1024*1024){deny("missing collision file");return;}
  std::string meshBytes(static_cast<size_t>(mesh.tellg()),'\0');mesh.seekg(0);if(!mesh.read(meshBytes.data(),meshBytes.size())){deny("collision read failed");return;}
  unsigned char meshHash[SHA256_DIGEST_LENGTH]{};static const unsigned char expectedMesh[]={0xb9,0xaf,0xdd,0x96,0x47,0x50,0x4c,0x5b,0xdb,0x8c,0xdd,0x88,0xca,0x13,0xc3,0xef,0x80,0x1a,0xd3,0x0f,0x19,0xbc,0x54,0x8a,0xc3,0x73,0xcf,0x21,0xd8,0x61,0x0e,0x6a};
  if(!SHA256(reinterpret_cast<const unsigned char*>(meshBytes.data()),meshBytes.size(),meshHash)||std::memcmp(meshHash,expectedMesh,sizeof(expectedMesh))){deny("collision file does not match validated Stratholme export");return;}
  std::istringstream meshStream(meshBytes);
  if(!readMesh(meshStream,tris)||tris.size()!=1112||!romRead(dir/"baserom.us.z64",rom)||!rt.load(dir)){deny("missing/invalid pilot assets or 64-bit runtime");return;}
  MBVec3 p0=pos(p);float yaw=p->GetOrientation();if(rt.open(rom.data(),uint32_t(rom.size()),{center,scale},tris.data(),uint32_t(tris.size()),p0,yaw)!=MB_OK){deny("no native spawn floor");return;}
  MBUpdate prime{};MBInput in{};in.camera_yaw=yaw;
  // Native Mario begins with a spawn animation. Let it settle before granting control.
  for(unsigned i=0;i<31;++i)if(rt.update(1.f/30.f,in,&prime)!=MB_OK||prime.steps!=1||!validStep(p0,prime.state)||distance(p0,prime.state.position)>.75f){rt.close();deny("collision spawn mismatch");return;}
  pilot.owner=p->GetSession();pilot.guid=p->GetGUID();pilot.instance=p->GetInstanceId();pilot.state=prime.state;pilot.seen=pilot.lastInput=Clock::now();pilot.reportedAction=prime.state.action;pilot.mailbox={};pilot.simulated=false;pilot.accumulated=0;
  p->StopMoving();p->AttackStop();p->SetClientControl(p,false,true);reply(p,"READY");say(p,"Mario server physics pilot active. Out-of-combat only, stay inside the test area. Ctrl+F7 exits.");LOG_INFO("module","Mario physics pilot v0.8.1 started for {} ({} triangles)",p->GetName(),tris.size());
 }catch(std::exception const& e){if(pilot.owner==p->GetSession())stop(p,"start exception");else{if(rt.ready)rt.close();deny("asset exception");}LOG_ERROR("module","Mario pilot start exception: {}",e.what());}
}
// Only server-created segments are ever accepted while the movement lease is held.
// Keep ACKs for teleport, root, knockback, speed and spline completion in the normal core path.
bool movementReport(uint16 op){switch(op){case MSG_MOVE_START_FORWARD:case MSG_MOVE_START_BACKWARD:case MSG_MOVE_STOP:case MSG_MOVE_START_STRAFE_LEFT:case MSG_MOVE_START_STRAFE_RIGHT:case MSG_MOVE_STOP_STRAFE:case MSG_MOVE_JUMP:case MSG_MOVE_START_TURN_LEFT:case MSG_MOVE_START_TURN_RIGHT:case MSG_MOVE_STOP_TURN:case MSG_MOVE_START_PITCH_UP:case MSG_MOVE_START_PITCH_DOWN:case MSG_MOVE_STOP_PITCH:case MSG_MOVE_SET_RUN_MODE:case MSG_MOVE_SET_WALK_MODE:case MSG_MOVE_FALL_LAND:case MSG_MOVE_START_SWIM:case MSG_MOVE_STOP_SWIM:case MSG_MOVE_SET_FACING:case MSG_MOVE_SET_PITCH:case MSG_MOVE_HEARTBEAT:case CMSG_MOVE_FALL_RESET:case CMSG_MOVE_CHNG_TRANSPORT:case CMSG_MOVE_SET_FLY:case MSG_MOVE_START_ASCEND:case MSG_MOVE_STOP_ASCEND:case MSG_MOVE_START_DESCEND:return true;default:return false;}}
class MarioPilotPackets : public ServerScript {public:MarioPilotPackets():ServerScript("MarioPilotPackets"){}bool CanPacketReceive(WorldSession* session,WorldPacket const& packet)override{if(!movementReport(packet.GetOpcode()))return true;std::lock_guard<std::mutex> lock(mutex);return !session||pilot.owner!=session;}};
class MarioPilotPlayer : public PlayerScript {
public:MarioPilotPlayer():PlayerScript("MarioPilotPlayer"){}
 bool OnPlayerCanUseChat(Player* p,uint32 type,uint32 lang,std::string& msg,Player* receiver) override{
  if(type!=CHAT_MSG_WHISPER||lang!=uint32(LANG_ADDON)||p!=receiver||msg.compare(0,sizeof(prefix)-1,prefix)!=0)return true;
  Command cmd=parse(msg);if(cmd.kind==Command::Invalid)return false;
  if(!configured()||p->GetSession()->GetSecurity()<=SEC_PLAYER){reply(p,"OFF disabled or not authorized");return false;}
  std::lock_guard<std::mutex> lock(mutex);auto session=p->GetSession();
  if(cmd.kind==Command::Start){if(!pilot.owner&&!pilot.pending){pilot.pending=session;pilot.pendingGuid=p->GetGUID();}else if(pilot.owner==session)reply(p,"READY");else reply(p,"OFF busy");}
  else if(cmd.kind==Command::Stop){if(pilot.owner==session)pilot.stop=true;if(pilot.pending==session){pilot.pending=nullptr;pilot.pendingGuid={};reply(p,"OFF cancelled");}}
  else if(pilot.owner==session&&pilot.guid==p->GetGUID()&&!pilot.stop){auto now=Clock::now();if(now-pilot.lastInput>=std::chrono::milliseconds(15)&&pilot.mailbox.accept(cmd)){pilot.lastInput=pilot.seen=now;}}
  return false; // consumed privately; never forwarded as chat
 }
 void OnPlayerUpdate(Player* p,uint32 diff) override{
  std::lock_guard<std::mutex> lock(mutex);auto session=p->GetSession();
  if(pilot.pending==session&&pilot.pendingGuid==p->GetGUID()){pilot.pending=nullptr;pilot.pendingGuid={};begin(p);return;}
  if(pilot.owner!=session||pilot.guid!=p->GetGUID())return;
  const char* reason=nullptr;
  if(pilot.stop)reason="client requested stop";
  else if(!eligible(p)){
   if(p->IsInCombat())reason="entered combat";
   else if(!p->IsAlive())reason="player died";
   else if(!inside(pos(p)))reason="player outside pilot boundary";
   else if(p->IsInWater())reason="player entered water";
   else if(p->HasUnitState(UNIT_STATE_ROOT|UNIT_STATE_STUNNED|UNIT_STATE_FLEEING|UNIT_STATE_CONFUSED|UNIT_STATE_CHARMED|UNIT_STATE_POSSESSED|UNIT_STATE_CASTING|UNIT_STATE_CHARGING|UNIT_STATE_JUMPING))reason="player restricted unit state";
   else reason="player no longer eligible (gear, map, enrollment, transport or control)";
  }
  else if(p->GetInstanceId()!=pilot.instance)reason="instance changed";
  else if(Clock::now()-pilot.seen>std::chrono::milliseconds(leaseMs))reason="input watchdog expired";
  else if(diff>250)reason="server update exceeded 250 ms";
  if(reason){LOG_INFO("module","Mario pilot stop diagnostic: {} seq={} tick={} pos {:.2f} {:.2f} {:.2f} inputAgeMs={} diff={}",reason,pilot.mailbox.seq,pilot.state.tick,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-pilot.seen).count(),diff);stop(p,reason);return;}
  // Native Unit::UpdateSplineMovement executes before this callback, so do not
  // advance simulation again until the previous authoritative segment has arrived.
  pilot.accumulated=std::min(.1f,pilot.accumulated+diff*.001f);if(!p->movespline->Finalized())return;
  if(pilot.simulated&&distance(pos(p),pilot.state.position)>.5f){stop(p,"native position diverged");return;}
  if(pilot.accumulated<1.f/30.f)return;pilot.accumulated-=1.f/30.f;
  MBVec3 prior=pos(p);MBUpdate u{};auto in=pilot.mailbox.consume();
  auto result=rt.update(1.f/30.f,in,&u);
  const char* failure=result!=MB_OK?"native update failed":u.steps!=1?"unexpected native step count":stepFailure(prior,u.state);
  if(failure){LOG_INFO("module","Mario pilot invalid step: {} tick={} action={} prior {:.2f} {:.2f} {:.2f} dest {:.2f} {:.2f} {:.2f} velocity {:.2f} {:.2f} {:.2f}",failure,u.state.tick,u.state.action,prior.x,prior.y,prior.z,u.state.position.x,u.state.position.y,u.state.position.z,u.state.velocity.x,u.state.velocity.y,u.state.velocity.z);stop(p,failure);return;}
  auto dest=u.state.position;float dist=distance(prior,dest);
  if(dist>.01f&&!p->GetMap()->isInLineOfSight(prior.x,prior.y,prior.z+.6f,dest.x,dest.y,dest.z+.6f,p->GetPhaseMask(),LINEOFSIGHT_CHECK_GOBJECT_ALL,VMAP::ModelIgnoreFlags::Nothing)){LOG_INFO("module","Mario pilot dynamic obstacle: prior {:.2f} {:.2f} {:.2f} dest {:.2f} {:.2f} {:.2f}",prior.x,prior.y,prior.z,dest.x,dest.y,dest.z);stop(p,"dynamic obstacle");return;}
  // Linear segments preserve the SM64 path; no navmesh-generated path, teleport,
  // speed aura, flying flag, fabricated client position or anti-cheat override.
  float angle=std::fmod(u.state.facing+6.28318530718f,6.28318530718f);
  if(dist>.008f||std::abs(std::remainder(angle-p->GetOrientation(),6.28318530718f))>.025f){Movement::MoveSplineInit init(p);init.MoveTo(dest.x,dest.y,dest.z,false);init.SetFacing(angle);init.SetVelocity(std::max(.1f,dist*30.f));if(init.Launch()<=0){stop(p,"spline rejected");return;}}
  pilot.state=u.state;pilot.simulated=true;
  if(u.state.action!=pilot.reportedAction){pilot.reportedAction=u.state.action;LOG_INFO("module","Mario native action {} at tick {}, pos {:.2f} {:.2f} {:.2f}",u.state.action,u.state.tick,dest.x,dest.y,dest.z);}
  for(unsigned i=0;i<u.event_count;++i)LOG_INFO("module","Mario pilot native impact {} tick {} (diagnostic only)",u.events[i].kind,u.events[i].tick);
 }
 void OnPlayerLogout(Player* p) override{std::lock_guard<std::mutex> lock(mutex);if(pilot.pending==p->GetSession()){pilot.pending=nullptr;pilot.pendingGuid={};}if(pilot.owner==p->GetSession())stop(p,"logout",false);}
 bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override{std::lock_guard<std::mutex> lock(mutex);if(pilot.owner==p->GetSession())stop(p,"teleport");return true;}
 void OnPlayerMapChanged(Player* p) override{std::lock_guard<std::mutex> lock(mutex);if(pilot.owner==p->GetSession())stop(p,"map change");}
};
}
void AddMarioPhysicsPilotScripts(){new MarioPilotPackets();new MarioPilotPlayer();}
