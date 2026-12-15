// SPDX-License-Identifier: GPL-3.0-or-later
// Player-anchored Mario model and controller-driven native movement for a private test client. No coordinate writes or fabricated packets.
#include <windows.h>
#include <bcrypt.h>
#include <d3d9.h>
#include <wxl/PluginApi.h>
#include "engine/events/Event.hpp"
#include "game/Camera.hpp"
#include "game/World.hpp"
#include "game/Pick.hpp"
#include "game/Script.hpp"
#include "game/Unit.hpp"
#include <intrin.h>
// WinUser.h defines MB_OK for MessageBox. The bridge uses the same name
// for its zero-valued success enum. This translation unit does not use MessageBox.
#ifdef MB_OK
#undef MB_OK
#endif
#include "mario_client.h"
#include "terrain_patch.h"
#include "weapon_trigger.h"
#include "player_model.h"
#include "physics_driver.h"
#include "native_input.h"
#include "../bridge/host/render_projection.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <chrono>
#include <atomic>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <cstdlib>
#include <limits>
#include <cstdio>
#include <string>
namespace {
using namespace wxl::events;
namespace w=wxl::game::world; namespace c=wxl::game::camera; namespace script=wxl::game::script;
const WXL_Api* api=nullptr;
std::atomic<bool> inWorld{false}; // confirmed by live player, not solely by enter event
std::atomic<bool> enterSeen{false}; std::atomic<bool> gearShown{false};
std::atomic<unsigned long long> lastSceneTick{0};
unsigned long long playerGuid=0; int playerMap=-1; unsigned long long lastGearPoll=0;
mario_test::WeaponTrigger weapon; bool luaWarning=false; const char* lastPlayerWait=nullptr;
 std::atomic<unsigned> generation{0};
unsigned currentGeneration=0; DWORD ownerThread=0; bool active=false,metal=false,prevMetal=false;
std::atomic<bool> request{false}, keyHeld{false};
std::atomic<unsigned> sceneCount{0}, frameCount{0};
std::atomic<bool> hasDepth{false};
std::atomic<unsigned long long> requestAt{0};
std::atomic<bool> reportedPending{false};
unsigned reportedDraw=0;
std::atomic<void*> hideModel{nullptr};std::atomic<DWORD> lastGoodDraw{0};std::atomic<unsigned> hiddenCount{0};
std::atomic<bool> hideEnabled{true};bool hideHook=false,disabled=false,failedStart=false;
using Drawable=int(__fastcall*)(void*,void*,int,int);Drawable originalDrawable=nullptr;
void* observedModel=nullptr;unsigned lastLoggedHidden=0;bool hideReported=false;
MBState state{};mario_model::Motion motion;
mario_physics::Driver driver; mario_physics::NativeInput nativeKeys;
std::atomic<bool> controlEnabled{true};bool controllerActive=false,controllerConnected=false,controlLogged=false,bindingsWarned=false,chatWarning=false,attackWarned=false;
WORD forwardKey=0,leftKey=0,rightKey=0,jumpKey=0;DWORD lastBindingPoll=0;bool bindingsReady=false;
void releaseCamera();
void releaseControls();
void stopPilot();
std::chrono::steady_clock::time_point last;
using CameraBuild=void(__cdecl*)(const float*,const float*);CameraBuild originalCamera=nullptr;
std::atomic<bool> cameraReady{false},centerCamera{true};bool cameraHook=false,cameraLogged=false,cameraCallbackLogged=false;
MBVec3 cameraPlayer{};DWORD cameraSampleTime=0;unsigned lastClipReport=0;bool offscreen=false;
struct Runtime {
 HMODULE sm=nullptr,bridge=nullptr,host=nullptr;
 decltype(&mb_abi_version) abi=nullptr; decltype(&mb_open) open=nullptr; decltype(&mb_close) close=nullptr; decltype(&mb_update) update=nullptr; decltype(&mb_correct) correct=nullptr; decltype(&mb_set_metal) setMetal=nullptr; decltype(&mb_suspend_input) suspend=nullptr;
 decltype(&mc_abi_version) cabi=nullptr; decltype(&mc_poll) poll=nullptr; decltype(&mc_map_input) map=nullptr; decltype(&mc_reset_input) reset=nullptr; decltype(&mc_stop_vibration) stop=nullptr;
 using Draw=HRESULT(__cdecl*)(IDirect3DDevice9*,const D3DMATRIX*,const D3DMATRIX*,const D3DMATRIX*); using Release=void(__cdecl*)(); Draw draw=nullptr; Release release=nullptr;
 using Build=unsigned(__cdecl*)();Build build=nullptr;
 bool ready=false,tried=false;
} rt;
void releaseControls(){nativeKeys.release();releaseCamera();driver.reset();if(controllerActive&&rt.ready){rt.suspend();rt.reset();}controllerActive=false;}
void log(int level,const char* msg){api->Log(level,"MarioWorldTest","%s",msg);}
std::filesystem::path root(){wchar_t b[32768]{}; DWORD n=GetModuleFileNameW(nullptr,b,32768);if(!n||n==32768)throw std::runtime_error("Cannot resolve game path");return std::filesystem::path(b).parent_path();}
template<class T> bool bind(T& dst,HMODULE h,const char* name){dst=reinterpret_cast<T>(GetProcAddress(h,name));return dst!=nullptr;}
bool load(){if(rt.tried)return rt.ready;rt.tried=true;auto dir=root()/L"MarioRuntime";
 auto dll=[&](const wchar_t* n){auto path=dir/n;auto h=LoadLibraryExW(path.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);if(!h){DWORD err=GetLastError();api->Log(WXL_LOG_ERROR,"MarioWorldTest","DLL load failed: %ls (Win32 %lu)",n,static_cast<unsigned long>(err));}else api->Log(WXL_LOG_INFO,"MarioWorldTest","DLL loaded: %ls",n);return h;};
 rt.sm=dll(L"sm64.dll"); if(!rt.sm)return false;rt.bridge=dll(L"libmario_bridge.dll");if(!rt.bridge)return false;rt.host=dll(L"libmario_client_host.dll");if(!rt.host)return false;
 #define B(field,h,name) if(!bind(rt.field,rt.h,#name)){api->Log(WXL_LOG_ERROR,"MarioWorldTest","Missing export: %s",#name);return false;}
 B(abi,bridge,mb_abi_version); B(open,bridge,mb_open);B(close,bridge,mb_close);B(update,bridge,mb_update);B(correct,bridge,mb_correct);B(setMetal,bridge,mb_set_metal);B(suspend,bridge,mb_suspend_input);
 B(cabi,host,mc_abi_version);B(poll,host,mc_poll);B(map,host,mc_map_input);B(reset,host,mc_reset_input);B(stop,host,mc_stop_vibration);B(draw,host,mc_d3d9_draw_anchored);B(build,host,mc_d3d9_build);B(release,host,mc_d3d9_release);
 #undef B
 auto b=rt.abi(), h=rt.cabi();api->Log(WXL_LOG_INFO,"MarioWorldTest","Native ABI bridge=%u host=%u",static_cast<unsigned>(b),static_cast<unsigned>(h));auto v=rt.build();api->Log(WXL_LOG_INFO,"MarioWorldTest","Renderer build=%u (expected 801)",v);return rt.ready=b==MB_ABI_VERSION&&h==MC_ABI_VERSION&&v==801;
}
bool validRom(std::vector<uint8_t>& bytes){
 std::ifstream f(root()/L"MarioRuntime"/L"baserom.us.z64",std::ios::binary|std::ios::ate);if(!f||f.tellg()!=8388608)return false;bytes.resize(8388608);f.seekg(0);if(!f.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;DWORD len=0,n=0;unsigned char digest[20]{};bool ok=false;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA1_ALGORITHM,nullptr,0)<0)return false;
 if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&len),sizeof(len),&n,0)>=0&&len>0&&len<100000){std::vector<uint8_t> obj(len);if(BCryptCreateHash(alg,&hash,obj.data(),len,nullptr,0,0)>=0){ok=BCryptHashData(hash,bytes.data(),static_cast<ULONG>(bytes.size()),0)>=0&&BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;BCryptDestroyHash(hash);}}
 BCryptCloseAlgorithmProvider(alg,0);constexpr unsigned char expected[]={0x9b,0xef,0x11,0x28,0x71,0x7f,0x95,0x81,0x71,0xa4,0xaf,0xac,0x3e,0xd7,0x8e,0xe2,0xbb,0x4e,0x86,0xce};return ok&&std::memcmp(digest,expected,sizeof(digest))==0;
}
void restoreModel(){hideModel.store(nullptr);lastGoodDraw.store(0);}
void end(){stopPilot();releaseControls();cameraReady=false;restoreModel();if(!active)return;rt.stop();rt.reset();rt.release();rt.close();active=false;motion.reset();log(WXL_LOG_INFO,"Mario form inactive; native player model restored.");}
bool sameThread(){return ownerThread==0||ownerThread==GetCurrentThreadId();}
void __cdecl enter(void*,const void* raw){cameraReady=false;restoreModel();enterSeen=true;++generation;auto a=static_cast<const WorldEnterArgs*>(raw);api->Log(WXL_LOG_INFO,"MarioWorldTest","World enter: map=%u",a?a->mapId:0xffffffffu);}
void __cdecl leave(void*,const void*){if(sameThread())releaseControls();cameraReady=false;restoreModel();inWorld=false;enterSeen=false;gearShown=false;++generation;request=false;keyHeld=false;if(sameThread())end();}
void __cdecl lost(void*,const void*){if(sameThread())releaseControls();cameraReady=false;restoreModel();if(sameThread()&&rt.ready)rt.release();}
// Pinned named WXL camera matrix seam. Change only the aim of the equipped local
// player's camera; let the native engine build the actual world matrices and culling.
// No modification of the player, camera eye, zoom, collision, or server state.
void __cdecl buildCamera(const float* eye,const float* target){
 if(!originalCamera)return;
 MBVec3 aim{};
 if(eye&&target&&ownerThread&&sameThread()&&cameraReady.load()&&!cameraCallbackLogged){cameraCallbackLogged=true;api->Log(WXL_LOG_INFO,"MarioWorldTest","Camera build callback: eye=(%.2f,%.2f,%.2f) native target=(%.2f,%.2f,%.2f)",eye[0],eye[1],eye[2],target[0],target[1],target[2]);}
 if(eye&&target&&sameThread()&&ownerThread&&cameraReady.load()&&centerCamera.load()&&inWorld.load()&&gearShown.load()&&DWORD(GetTickCount()-cameraSampleTime)<250u&&mario_model::cameraAim({eye[0],eye[1],eye[2]},{target[0],target[1],target[2]},cameraPlayer,aim)){
  float adjusted[3]={aim.x,aim.y,aim.z};
  if(!cameraLogged){cameraLogged=true;api->Log(WXL_LOG_INFO,"MarioWorldTest","Camera aim centered: original=(%.2f,%.2f,%.2f) Mario=(%.2f,%.2f,%.2f); native eye preserved",target[0],target[1],target[2],aim.x,aim.y,aim.z);}
  originalCamera(eye,adjusted);return;
 }
 originalCamera(eye,target);
}
// Do not change model memory or hide other characters. Only suppress the current player's
// root instance in the two pinned world queue sites, and only following a successful draw.
int __fastcall drawable(void* instance,void* edx,int a,int b){
 auto ret=reinterpret_cast<uintptr_t>(_ReturnAddress());
 int result=originalDrawable?originalDrawable(instance,edx,a,b):1;
 if(result&&instance&&instance==hideModel.load()&&hideEnabled.load()&&inWorld.load()&&gearShown.load()&&a==0&&b==0&&mario_model::worldQueue(ret)&&sameThread()&&DWORD(GetTickCount()-lastGoodDraw.load())<250u){++hiddenCount;return 0;}
 return result;
}
// Query the existing Wrath Lua APIs through the pinned WXL SDK. These reads do not cast,
// send packets, alter inventory, or register new Lua globals. Only used in the world-scene callback.
struct LuaStack {void* L;int top;~LuaStack(){script::SetTop(L,top);}};
bool playerLuaReady(){
 auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};
 script::PushGlobal(L,"UnitGUID");if(script::Type(L,-1)!=script::kTypeFunction)return false;
 script::PushString(L,"player");if(script::PCall(L,1,1,0)!=0)return false;
 if(!script::IsString(L,-1))return false;auto g=script::ToString(L,-1);return g&&*g;
}
bool readWeapon(uint32_t& id){
 auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};
 // Prefer the numeric API, but older UI builds may only expose the item-link API.
 script::PushGlobal(L,"GetInventoryItemID");
 if(script::Type(L,-1)==script::kTypeFunction){
  script::PushString(L,"player");script::PushNumber(L,16);if(script::PCall(L,2,1,0)==0&&script::IsNumber(L,-1)){
   double n=script::ToNumber(L,-1);if(std::isfinite(n)&&n>=0&&n<=4294967295.0&&std::floor(n)==n){id=static_cast<uint32_t>(n);return true;}
  }
 }
 script::SetTop(L,guard.top);script::PushGlobal(L,"GetInventoryItemLink");if(script::Type(L,-1)!=script::kTypeFunction)return false;
 script::PushString(L,"player");script::PushNumber(L,16);if(script::PCall(L,2,1,0)!=0)return false;
 if(script::Type(L,-1)==script::kTypeNil){id=0;return true;}
 auto link=script::ToString(L,-1);auto part=link?std::strstr(link,"item:"):nullptr;if(!part)return false;
 char* endp=nullptr;auto n=std::strtoul(part+5,&endp,10);if(endp==part+5||(*endp!=':'&&*endp!='|')||!n)return false;
 id=static_cast<uint32_t>(n);return true;
}
void clearPlayer(){end();lastBindingPoll=0;bindingsReady=false;controlLogged=false;bindingsWarned=false;playerGuid=0;playerMap=-1;lastGearPoll=0;weapon.reset();gearShown=false;inWorld=false;luaWarning=false;failedStart=false;disabled=false;observedModel=nullptr;hideReported=false;}
bool waitPlayer(const char* reason){if(playerGuid)clearPlayer();if(!lastPlayerWait||std::strcmp(lastPlayerWait,reason)!=0){lastPlayerWait=reason;api->Log(WXL_LOG_INFO,"MarioWorldTest","Waiting for live player: %s",reason);}return false;}
bool livePlayer(){
 // Character selection and loading screens can render world scenery too. Require the
 // actual player unit, a valid map and a live Lua player token before touching its object.
 if(!playerLuaReady())return waitPlayer("Lua player GUID unavailable");
 int map=w::CurrentMapId();if(map<0)return waitPlayer("no current map");
 auto guid=w::ActivePlayerGuid();if(!guid)return waitPlayer("no active player GUID");
 auto unit=w::ResolveObject(guid,w::kTypeMaskPlayer);if(!unit)return waitPlayer("active player object not resolved");
 float p[3];w::UnitPosition(unit,p);if(!mario_test::finite({p[0],p[1],p[2]}))return waitPlayer("player position invalid");
 if(guid!=playerGuid||map!=playerMap){clearPlayer();playerGuid=guid;playerMap=map;api->Log(WXL_LOG_INFO,"MarioWorldTest","Live player confirmed: map=%d (world-enter event seen=%d)",map,int(enterSeen.load()));}
 lastPlayerWait=nullptr;inWorld=true;return true;
}
void pollWeapon(){auto now=GetTickCount64();if(lastGearPoll&&now-lastGearPoll<150)return;lastGearPoll=now;uint32_t id=0;
 if(!readWeapon(id)){if(!luaWarning){log(WXL_LOG_WARN,"Main-hand item query unavailable; restoring original model until equipment is known.");luaWarning=true;}gearShown=false;return;}
 luaWarning=false;bool change=!weapon.known||weapon.equipped!=mario_test::isMarioWeapon(id);weapon.observe(id);gearShown=weapon.equipped;
 if(change){failedStart=false;disabled=false;api->Log(WXL_LOG_INFO,"MarioWorldTest","Main-hand item=%u Mario weapon=%d",id,int(weapon.equipped));}
}
bool luaFlag(const char* name,const char* arg=nullptr){auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};script::PushGlobal(L,name);if(script::Type(L,-1)!=script::kTypeFunction)return false;if(arg)script::PushString(L,arg);return script::PCall(L,arg?1:0,1,0)==0&&script::ToBoolean(L,-1);}
// Resolve current native bindings instead of silently sending keys to unrelated actions.
bool boundTo(const char* keyName,const char* action){auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};
 script::PushGlobal(L,"GetBindingAction");if(script::Type(L,-1)!=script::kTypeFunction)return false;script::PushString(L,keyName);
 if(script::PCall(L,1,1,0)!=0||!script::IsString(L,-1))return false;const char* b=script::ToString(L,-1);return b&&std::strcmp(b,action)==0;
}
WORD binding(const char* action){struct Key{const char* name;WORD vk;};static const Key candidates[]={{"W",'W'},{"UP",VK_UP},{"A",'A'},{"LEFT",VK_LEFT},{"D",'D'},{"RIGHT",VK_RIGHT},{"SPACE",VK_SPACE},{"S",'S'},{"DOWN",VK_DOWN},{"Q",'Q'},{"E",'E'},{"F",'F'},{"G",'G'},{"R",'R'},{"T",'T'},{"TAB",VK_TAB},{"M",'M'},{"F5",VK_F5},{"F6",VK_F6},{"F7",VK_F7},{"1",'1'},{"2",'2'},{"3",'3'},{"4",'4'},{"5",'5'},{"6",'6'},{"7",'7'},{"8",'8'},{"9",'9'},{"0",'0'}};for(auto& k:candidates)if(boundTo(k.name,action))return k.vk;return 0;}
void pollBindings(){DWORD now=GetTickCount();if(lastBindingPoll&&DWORD(now-lastBindingPoll)<1000)return;lastBindingPoll=now;
 WORD f=binding("MOVEFORWARD"),l=binding("TURNLEFT"),r=binding("TURNRIGHT"),j=binding("JUMP");
 if(f!=forwardKey||l!=leftKey||r!=rightKey||j!=jumpKey){releaseControls();forwardKey=f;leftKey=l;rightKey=r;jumpKey=j;}
 bindingsReady=f&&l&&r&&j;if(!bindingsReady&&!bindingsWarned){bindingsWarned=true;log(WXL_LOG_WARN,"Mario controller: bind Move Forward, Turn Left, Turn Right and Jump to simple keys (W,A,D,Space or arrows). Controller disabled until found.");}
 if(bindingsReady&&bindingsWarned){bindingsWarned=false;log(WXL_LOG_INFO,"Mario controller movement bindings restored.");}
}
// Read-only UI guard in the existing Lua context. Reinstall after UI reload;
// no protected input functions are replaced, no bindings or CVars modified.
bool keyboardBlocked(){auto L=script::Context();if(!L)return true;LuaStack guard{L,script::StackTop(L)};
 script::PushGlobal(L,"MarioPrivateInputBlocked070");
 if(script::Type(L,-1)!=script::kTypeFunction){script::SetTop(L,guard.top);
  script::Execute("function MarioPrivateInputBlocked070() if type(GetCurrentKeyBoardFocus) ~= 'function' then return true end if GetCurrentKeyBoardFocus() then return true end if ChatEdit_GetActiveWindow and ChatEdit_GetActiveWindow() then return true end local names={'GameMenuFrame','InterfaceOptionsFrame','VideoOptionsFrame','KeyBindingFrame','MacroFrame','StaticPopup1','StaticPopup2','CinematicFrame','MovieFrame','LootFrame','MerchantFrame','GossipFrame','QuestFrame','QuestLogFrame','TaxiFrame','TradeFrame','MailFrame','BankFrame','AuctionFrame','TrainerFrame','SpellBookFrame'} for _,name in ipairs(names) do local f=_G[name] if f and f.IsShown and f:IsShown() then return true end end return false end", "MarioPrivateInputGuard");
  script::PushGlobal(L,"MarioPrivateInputBlocked070");
 }
 if(script::Type(L,-1)!=script::kTypeFunction||script::PCall(L,0,1,0)!=0){if(!chatWarning){chatWarning=true;log(WXL_LOG_WARN,"Mario controller: UI focus guard unavailable; controller disabled to protect text input.");}return true;}
 return script::ToBoolean(L,-1);
}
// Use ordinary native camera API, without changing eye position/collision state.
// If the client's normal script restrictions reject these calls, keep mouse camera.
int cameraH=0,cameraV=0;bool cameraInputFailed=false;
bool nativeCameraCall(const char* name){auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};script::PushGlobal(L,name);return script::Type(L,-1)==script::kTypeFunction&&script::PCall(L,0,0,0)==0;}
void releaseCamera(){if(cameraH)nativeCameraCall(cameraH<0?"MoveViewLeftStop":"MoveViewRightStop");if(cameraV)nativeCameraCall(cameraV<0?"MoveViewDownStop":"MoveViewUpStop");cameraH=cameraV=0;}
void driveCamera(const MCFrame& f){if(cameraInputFailed)return;int h=f.yaw_delta<-.004f?1:f.yaw_delta>.004f?-1:0;int v=f.pitch_delta>.004f?1:f.pitch_delta<-.004f?-1:0;
 bool ok=true;if(h!=cameraH){if(cameraH)ok=nativeCameraCall(cameraH<0?"MoveViewLeftStop":"MoveViewRightStop")&&ok;cameraH=h;if(h)ok=nativeCameraCall(h<0?"MoveViewLeftStart":"MoveViewRightStart")&&ok;}
 if(v!=cameraV){if(cameraV)ok=nativeCameraCall(cameraV<0?"MoveViewDownStop":"MoveViewUpStop")&&ok;cameraV=v;if(v)ok=nativeCameraCall(v<0?"MoveViewDownStart":"MoveViewUpStart")&&ok;}
 if(!ok){releaseCamera();cameraInputFailed=true;log(WXL_LOG_WARN,"Mario right-stick camera API unavailable/rejected; use the mouse camera.");}
}
// Read the actual visible action button slot. Fail closed on macros, items,
// changed bindings, or another spell. Rank variants are validated individually.
bool meleeSlot(unsigned kind,int button){auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};
 char name[32]{};std::snprintf(name,sizeof(name),"ActionButton%d",button);script::PushGlobal(L,name);if(script::Type(L,-1)!=script::kTypeTable)return false;
 script::PushString(L,"action");script::RawGet(L,-2);if(!script::IsNumber(L,-1))return false;double slot=script::ToNumber(L,-1);if(!std::isfinite(slot)||slot<1||slot>120||std::floor(slot)!=slot)return false;
 script::SetTop(L,guard.top);script::PushGlobal(L,"GetActionInfo");if(script::Type(L,-1)!=script::kTypeFunction)return false;script::PushNumber(L,slot);
 if(script::PCall(L,1,3,0)!=0||!script::IsString(L,-3)||!script::IsNumber(L,-2))return false;auto type=script::ToString(L,-3);double spell=script::ToNumber(L,-2);
 return type&&std::strcmp(type,"spell")==0&&std::isfinite(spell)&&spell>=90000&&spell<=90016&&std::floor(spell)==spell&&mario_physics::isMeleeSpell(kind,static_cast<unsigned>(spell));
}
void drive(const mario_physics::Intent& intent,const MCFrame& frame){
 // Release opposing controls before pressing new ones. Normal native collision,
 // movement restrictions, spell targeting and GCD remain in effect.
 if(!intent.forward)nativeKeys.set(forwardKey,false);if(!intent.left)nativeKeys.set(leftKey,false);if(!intent.right)nativeKeys.set(rightKey,false);
 if(intent.left)nativeKeys.set(leftKey,true);if(intent.right)nativeKeys.set(rightKey,true);if(intent.forward)nativeKeys.set(forwardKey,true);
 if(intent.jump)nativeKeys.pulse(jumpKey);
 if(intent.attack){int button=intent.attack==MB_PUNCH?1:2;const char* name=button==1?"1":"2";const char* action=button==1?"ACTIONBUTTON1":"ACTIONBUTTON2";
  if(boundTo(name,action)&&meleeSlot(intent.attack,button)){if(nativeKeys.pulse(WORD('0'+button)))api->Log(WXL_LOG_INFO,"MarioWorldTest","Native SM64 impact %u -> action button %d (server validates cast/GCD)",intent.attack,button);}
  else if(!attackWarned){attackWarned=true;log(WXL_LOG_WARN,"Put the current Mario Punch on bar button 1 and Mario Kick on button 2, with standard 1/2 bindings; no attack cast for unmatched slots.");}
 }
 if(frame.actions&MC_NEXT_TARGET){WORD k=binding("TARGETNEARESTENEMY");if(k)nativeKeys.pulse(k);}
 if(frame.actions&MC_PREV_TARGET){WORD k=binding("TARGETPREVIOUSENEMY");if(k)nativeKeys.pulse(k);}
 if(frame.actions&MC_INTERACT){WORD k=binding("INTERACTTARGET");if(k)nativeKeys.pulse(k);}
 if(frame.actions&MC_MAP){WORD k=binding("TOGGLEWORLDMAP");if(k)nativeKeys.pulse(k);}
 // Secondary and power-up slots deliberately chosen by the player. No macros or
 // spell IDs invoked directly: these are ordinary user-selected action buttons.
 struct PadAction{uint32_t mask;int slot;};static const PadAction actions[]={{MC_POWER,3},{MC_SECONDARY,4},{MC_ACTION_UP,5},{MC_ACTION_RIGHT,6},{MC_ACTION_DOWN,7},{MC_ACTION_LEFT,8}};
 for(auto a:actions)if(frame.actions&a.mask){char bindingName[32]{};std::snprintf(bindingName,sizeof(bindingName),"ACTIONBUTTON%d",a.slot);char keyName[2]={char('0'+a.slot),0};if(boundTo(keyName,bindingName))nativeKeys.pulse(WORD('0'+a.slot));}
 if(frame.actions&MC_GAME_MENU){releaseControls();nativeKeys.pulse(VK_ESCAPE);return;}
 driveCamera(frame);
 if(nativeKeys.failed){releaseControls();controlEnabled=false;log(WXL_LOG_ERROR,"Mario native input failed; controller disabled. Keyboard/mouse still work. F9 to retry.");nativeKeys.failed=false;}
}
bool start(float facing){
 log(WXL_LOG_INFO,"Starting anchored Mario player form (not an independent actor).");if(!load()){log(WXL_LOG_ERROR,"Missing or mismatched 0.8.1 runtime libraries; install v0.8.1 artifact.");return false;}std::vector<uint8_t> rom;if(!validRom(rom)){log(WXL_LOG_ERROR,"Missing or wrong US ROM in MarioRuntime.");return false;}
 // Warcraft still owns position and collision. This flat local stage generates animation
 // poses and controller movement intent. Actual movement and collision remain native WoW.
 std::vector<MBTriangle> tri;for(int y=-6;y<6;++y)for(int x=-6;x<6;++x){float a=x*8.f,b=y*8.f;MBTriangle t{};t.v[0]={a,b,0};t.v[1]={a+8,b,0};t.v[2]={a+8,b+8,0};tri.push_back(t);t.v[1]=t.v[2];t.v[2]={a,b+8,0};tri.push_back(t);}
 if(rt.open(rom.data(),static_cast<uint32_t>(rom.size()),{{0,0,0},50.f},tri.data(),static_cast<uint32_t>(tri.size()),{0,0,.4f},facing)!=MB_OK){log(WXL_LOG_ERROR,"libsm64 pose initialization failed.");return false;}
 MBUpdate prime{};MBInput idle{};idle.camera_yaw=facing;if(rt.update(1.f/30.f,idle,&prime)!=MB_OK||!prime.steps){rt.close();log(WXL_LOG_ERROR,"Initial pose simulation failed.");return false;}
 active=true;cameraLogged=false;cameraCallbackLogged=false;lastClipReport=0;offscreen=false;state=prime.state;motion.reset();last=std::chrono::steady_clock::now();reportedDraw=0;lastLoggedHidden=hiddenCount.load();hideReported=false;rt.reset();log(WXL_LOG_INFO,"Mario form ready: geometry follows live WoW position and facing; controller drives native movement.");return true;
}
bool focused(){HWND h=GetForegroundWindow();DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId();}
bool key(int v){return (GetAsyncKeyState(v)&0x8000)!=0;}
bool manualMovement(){const WORD keys[]={forwardKey,leftKey,rightKey,jumpKey,'W','A','S','D','Q','E',VK_UP,VK_LEFT,VK_RIGHT,VK_DOWN,VK_SPACE};for(auto k:keys)if(k&&!nativeKeys.held[k]&&key(k))return true;return false;}
// Opt-in server authority pilot. Input intent only; no client coordinates are sent.
std::atomic<bool> pilotWanted{false};
enum class PilotPhase { Idle, Waiting, Active, Stopping };
PilotPhase pilotPhase=PilotPhase::Idle;
DWORD pilotSince=0,pilotLast=0;uint32_t pilotSeq=0;unsigned pilotButtons=0;
bool pilotHelpers(){auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};script::PushGlobal(L,"MarioPilotSend080");if(script::Type(L,-1)==script::kTypeFunction)return true;script::SetTop(L,guard.top);
 script::Execute("MarioPilotStatus080=nil; if not MarioPilotFrame080 then MarioPilotFrame080=CreateFrame('Frame'); MarioPilotFrame080:RegisterEvent('CHAT_MSG_ADDON'); MarioPilotFrame080:SetScript('OnEvent',function(self,event,prefix,msg,channel,sender) if prefix=='MARIOPHYS8' and channel=='WHISPER' and sender==UnitName('player') then MarioPilotStatus080=msg end end) end; if RegisterAddonMessagePrefix then RegisterAddonMessagePrefix('MARIOPHYS8') end; function MarioPilotSend080(msg) local name=UnitName('player'); if not name then return false end SendAddonMessage('MARIOPHYS8',msg,'WHISPER',name); return true end; function MarioPilotRead080() local s=MarioPilotStatus080; MarioPilotStatus080=nil; return s end", "MarioPhysicsPilot080");
 script::PushGlobal(L,"MarioPilotSend080");return script::Type(L,-1)==script::kTypeFunction;
}
bool pilotSend(const char* message){if(!pilotHelpers())return false;auto L=script::Context();if(!L)return false;LuaStack guard{L,script::StackTop(L)};script::PushGlobal(L,"MarioPilotSend080");if(script::Type(L,-1)!=script::kTypeFunction)return false;script::PushString(L,message);return script::PCall(L,1,1,0)==0&&script::ToBoolean(L,-1);}
std::string pilotRead(){if(!pilotHelpers())return {};auto L=script::Context();if(!L)return {};LuaStack guard{L,script::StackTop(L)};script::PushGlobal(L,"MarioPilotRead080");if(script::Type(L,-1)!=script::kTypeFunction||script::PCall(L,0,1,0)!=0||!script::IsString(L,-1))return {};auto p=script::ToString(L,-1);return p?p:"";}
void stopPilot(){pilotWanted=false;if(pilotPhase==PilotPhase::Waiting||pilotPhase==PilotPhase::Active){log(WXL_LOG_INFO,"Client requested pilot STOP (local input/lifecycle guard or manual toggle).");pilotSend("STOP");pilotPhase=PilotPhase::Stopping;pilotSince=GetTickCount();}}
// Return true to suppress the old W/A/D/Space adapter until server authority has ended.
bool tickPilot(const MCFrame& f,bool allowed){
 if(!pilotWanted.load()&&pilotPhase==PilotPhase::Idle)return false;
 DWORD now=GetTickCount();auto status=pilotRead();
 if(status=="READY"&&pilotPhase==PilotPhase::Waiting){pilotPhase=PilotPhase::Active;pilotSince=now;pilotLast=0;pilotButtons=0;pilotSeq=0;log(WXL_LOG_INFO,"Server-authoritative physics pilot READY.");}
 if(status.rfind("OFF",0)==0){api->Log(WXL_LOG_INFO,"MarioWorldTest","Server physics: %s",status.c_str());pilotWanted=false;pilotPhase=PilotPhase::Idle;releaseControls();return true;}
 if(!pilotWanted.load()||(!allowed&&pilotPhase!=PilotPhase::Idle)){stopPilot();}
 if(pilotPhase==PilotPhase::Stopping){if(DWORD(now-pilotSince)>2500){pilotPhase=PilotPhase::Idle;releaseControls();log(WXL_LOG_WARN,"Server physics release timeout; lease should have expired.");}return true;}
 if(pilotPhase==PilotPhase::Waiting){if(DWORD(now-pilotSince)>5000){stopPilot();log(WXL_LOG_WARN,"Server pilot no READY reply; verify server module/config and addon channel.");}return true;}
 if(pilotPhase==PilotPhase::Idle){if(allowed&&f.active&&std::hypot(f.motion.stick_x,f.motion.stick_y)<.1f&&!f.motion.jump&&!f.motion.attack&&!f.motion.crouch){if(pilotSend("START")){pilotPhase=PilotPhase::Waiting;pilotSince=now;nativeKeys.release();log(WXL_LOG_INFO,"Requested server physics lease.");}else{pilotWanted=false;log(WXL_LOG_WARN,"Could not send physics request.");}}return true;}
 if(!allowed||!f.active){stopPilot();return true;}
 unsigned buttons=(f.motion.jump?1u:0u)|(f.motion.attack?2u:0u)|(f.motion.crouch?4u:0u);
 if(!pilotLast||DWORD(now-pilotLast)>=125||(buttons!=pilotButtons&&DWORD(now-pilotLast)>=35)){
  char msg[96]{};auto axis=[](float a){return int(std::lround(std::clamp(a,-1.f,1.f)*1000.f));};int yaw=int(std::lround(std::remainder(f.motion.camera_yaw,6.28318530718f)*1000.f));
  std::snprintf(msg,sizeof(msg),"I %u %d %d %d %u",++pilotSeq,axis(f.motion.stick_x),axis(f.motion.stick_y),yaw,buttons);
  if(!pilotSend(msg)){stopPilot();log(WXL_LOG_WARN,"Server physics input delivery failed.");}else{pilotLast=now;pilotButtons=buttons;}
 }
 driveCamera(f);return true;
}

void __cdecl input(void*,const void* raw){if(!raw)return;auto a=static_cast<const InputArgs*>(raw);if(a->message==WM_KILLFOCUS&&sameThread()){stopPilot();releaseControls();}if((a->message==WM_KEYDOWN||a->message==WM_SYSKEYDOWN)&&a->wparam==VK_F7&&focused()&&key(VK_CONTROL)&&!(a->lparam&(uintptr_t(1)<<30))){pilotWanted=!pilotWanted.load();if(a->handled)*a->handled=true;}if((a->message==WM_KEYDOWN||a->message==WM_SYSKEYDOWN)&&a->wparam==VK_F8&&focused()&&key(VK_CONTROL)&&!(a->lparam&(uintptr_t(1)<<30))){request=true;if(a->handled)*a->handled=true;}}
void __cdecl onFrame(void*,const void*){if(sameThread()&&(pilotPhase==PilotPhase::Active||pilotPhase==PilotPhase::Waiting)&&(!focused()||!controlEnabled.load()||(api->UiIsOpen&&api->UiIsOpen())||GetTickCount64()-lastSceneTick.load()>250))stopPilot();if(sameThread()&&(controllerActive||nativeKeys.anyHeld())&&(!focused()||!controlEnabled.load()||(api->UiIsOpen&&api->UiIsOpen())||GetTickCount64()-lastSceneTick.load()>250))releaseControls();if(frameCount.fetch_add(1)==0)log(WXL_LOG_INFO,"Present callback received.");if(sameThread()&&active&&GetTickCount64()-lastSceneTick.load()>1500){clearPlayer();log(WXL_LOG_INFO,"World scene inactive; Mario form released.");}}
void __cdecl panel(void*){api->UiText("Mario physics pilot v0.8.1 (server authority opt-in)");api->UiText(pilotPhase==PilotPhase::Active?"Server physics ACTIVE":pilotPhase==PilotPhase::Waiting?"Awaiting server READY":pilotWanted.load()?"Close overlay, release stick/buttons to request":"Server physics inactive");if(api->UiButton("Toggle Stratholme server physics (Ctrl+F7)")){if(pilotWanted.load()||pilotPhase!=PilotPhase::Idle)stopPilot();else pilotWanted=true;}api->UiText(controllerConnected?"Xbox controller connected":"Xbox controller not detected");api->UiText(controlEnabled.load()?"Controller enabled (neutral stick to arm)":"Controller disabled");if(api->UiButton("Toggle Mario controller input")){controlEnabled=!controlEnabled.load();if(!controlEnabled&&sameThread())releaseControls();else if(controlEnabled)cameraInputFailed=false;}api->UiText(gearShown.load()?"Mario main-hand weapon equipped.":"No Mario weapon equipped.");api->UiText(active?"Native pose ready.":"Native pose inactive.");api->UiText(hideHook?"Scoped native-model hide hook registered.":"Native-model hide unavailable (original stays visible).");api->UiText(hideEnabled.load()?"Original model suppression: ON":"Original model suppression: OFF");api->UiText(cameraHook?(centerCamera.load()?"Mario camera framing: ON":"Mario camera framing: OFF"):"Camera seam unavailable");if(api->UiButton("Toggle Mario camera framing"))centerCamera=!centerCamera.load();if(api->UiButton("Toggle original model suppression")){hideEnabled=!hideEnabled.load();if(!hideEnabled)restoreModel();}if(api->UiButton("Toggle Mario form / retry (Ctrl+F8)"))request=true;}
struct DepthGuard{IDirect3DDevice9* d;IDirect3DSurface9* old=nullptr;bool changed=false;~DepthGuard(){if(changed)d->SetDepthStencilSurface(old);if(old)old->Release();}};
void __cdecl render(void*,const void* raw){
 if(!raw)return;auto a=static_cast<const WorldSceneEndArgs*>(raw);hasDepth=a->sceneDepth!=nullptr;if(sceneCount.fetch_add(1)==0)api->Log(WXL_LOG_INFO,"MarioWorldTest","World scene callback: device=%p depth=%p",a->device,a->sceneDepth);
 lastSceneTick=GetTickCount64();struct SceneHeartbeat{~SceneHeartbeat(){lastSceneTick=GetTickCount64();}} heartbeat;
 if(!ownerThread)ownerThread=GetCurrentThreadId();if(!sameThread())return;
 if(currentGeneration!=generation.load()){clearPlayer();currentGeneration=generation.load();reportedDraw=0;}
 try{
 if(!livePlayer()){cameraReady=false;restoreModel();releaseControls();return;}pollWeapon();
 if(request.exchange(false)){if(active){disabled=true;end();}else{disabled=false;failedStart=false;}}
 if(!gearShown.load()||disabled||luaFlag("IsMounted")||luaFlag("UnitOnTaxi","player")||luaFlag("UnitInVehicle","player")||luaFlag("UnitIsDeadOrGhost","player")||luaFlag("IsSwimming")||luaFlag("IsFlying")){end();return;}
 auto unit=w::ResolveObject(playerGuid,w::kTypeMaskPlayer);if(!unit){clearPlayer();return;}float p[3]{};w::UnitPosition(unit,p);MBVec3 player{p[0],p[1],p[2]};float facing=w::Facing(unit);
 if(!mario_model::finite(player)||!std::isfinite(facing)){end();return;}
 if(!active){if(failedStart)return;if(!start(facing)){failedStart=true;return;}}
 cameraPlayer=player;cameraSampleTime=GetTickCount();cameraReady=true;
 auto model=wxl::game::unit::Model(unit);if(model!=observedModel){restoreModel();observedModel=model;hideReported=false;api->Log(WXL_LOG_INFO,"MarioWorldTest","Local player body instance=%p",model);}
 auto now=std::chrono::steady_clock::now();float dt=std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f);last=now;
 bool falling=luaFlag("IsFalling");MBInput anim=motion.sample(player,facing,dt,falling);
 MCPad pad{};MCFrame controls{};rt.poll(&pad);controllerConnected=pad.connected!=0;
 bool allowed=controlEnabled.load()&&pad.connected&&focused()&&!(api->UiIsOpen&&api->UiIsOpen())&&!keyboardBlocked()&&!key(VK_CONTROL)&&!key(VK_SHIFT)&&!key(VK_MENU)&&!key(VK_RBUTTON)&&!key(VK_LBUTTON);
 if(allowed&&pilotPhase==PilotPhase::Idle&&!pilotWanted.load()){pollBindings();allowed=bindingsReady&&nativeKeys.attach()&&!manualMovement();}
 // Normal native movement is allowed only when the player actually has focus.
 // Keyboard/mouse remain usable when the controller is neutral or unavailable.
 const float cameraYaw=mario_physics::cameraHeading(c::GetView(),facing);
 rt.map(pad,allowed?unsigned(MC_FOCUS|MC_ENROLLED|MC_APPROVED_MAP|MC_CAN_MOVE):0u,dt,cameraYaw,&controls);
 controls.motion.camera_yaw=cameraYaw; // right stick moves the real camera, not a fictional heading
 if(!allowed||!controls.active){if(controllerActive)releaseControls();else nativeKeys.release();if(pilotPhase==PilotPhase::Active||pilotPhase==PilotPhase::Waiting){api->Log(WXL_LOG_INFO,"MarioWorldTest","Pilot local guard: allowed=%d mapped=%d pad=%d focus=%d overlay=%d ctrl=%d shift=%d alt=%d mouse=%d",int(allowed),int(controls.active),int(pad.connected),int(focused()),int(api->UiIsOpen&&api->UiIsOpen()),int(key(VK_CONTROL)),int(key(VK_SHIFT)),int(key(VK_MENU)),int(key(VK_LBUTTON)||key(VK_RBUTTON)));stopPilot();}}
 else {if(!controllerActive){controllerActive=true;driver.reset();rt.suspend();if(!controlLogged)log(WXL_LOG_INFO,"Mario controller connected; native movement adapter armed after neutral input.");}
  if(std::hypot(controls.motion.stick_x,controls.motion.stick_y)>.12f||controls.motion.jump||controls.motion.attack||controls.motion.crouch||driver.coast>0)anim=controls.motion;
  else if(driver.armed&&motion.speed<.18f)anim=controls.motion;
 }

 bool authority=tickPilot(controls,allowed);if(authority)nativeKeys.release();
 // A failed draw must not reset the active controller transport.
 auto drawFailed=[&](){restoreModel();if(!authority)releaseControls();};

 // Recenter the invisible animation stage occasionally. The display anchor never moves.
 if(std::hypot(state.position.x,state.position.y)>35.f||std::abs(state.position.z)>8.f){if(rt.correct({0,0,.4f},facing)!=MB_OK){end();failedStart=true;return;}dt=1.f/30.f;}
 MBUpdate u{};if(rt.update(dt,anim,&u)!=MB_OK){end();failedStart=true;return;}state=u.state;
  if(!a->device||!a->sceneDepth){drawFailed();return;}auto dev=static_cast<IDirect3DDevice9*>(a->device);DepthGuard guard{dev};HRESULT hr=dev->GetDepthStencilSurface(&guard.old);if(FAILED(hr)&&hr!=D3DERR_NOTFOUND){drawFailed();return;}hr=dev->SetDepthStencilSurface(static_cast<IDirect3DSurface9*>(a->sceneDepth));if(FAILED(hr)){drawFailed();return;}guard.changed=true;
 D3DMATRIX world{},view{},proj{};if(!mario_model::anchor(state.position,state.facing,player,facing,mario_model::scale,&world.m[0][0])){drawFailed();return;}
 std::memcpy(&view,c::GetView(),sizeof(view));std::memcpy(&proj,c::GetProjection(),sizeof(proj));for(int i=0;i<4;++i)for(int j=0;j<4;++j)if(!std::isfinite(view.m[i][j])||!std::isfinite(proj.m[i][j])){drawFailed();return;}
 // Log actual matrix projection of feet and torso, not just a successful draw.
 auto foot=mario_render::transform(mario_render::clip(player,&view.m[0][0]),&proj.m[0][0]);
 auto chest=mario_render::transform(mario_render::clip({player.x,player.y,player.z+1.f},&view.m[0][0]),&proj.m[0][0]);
 unsigned nowMs=GetTickCount();if(!lastClipReport||DWORD(nowMs-lastClipReport)>=5000u){lastClipReport=nowMs;D3DVIEWPORT9 vp{};dev->GetViewport(&vp);api->Log(WXL_LOG_INFO,"MarioWorldTest","Camera diagnostic: feet NDC=(%.3f,%.3f) chest NDC=(%.3f,%.3f) w=%.3f viewport=%ux%u centered=%d",foot.w>0?foot.x/foot.w:0.f,foot.w>0?foot.y/foot.w:0.f,chest.w>0?chest.x/chest.w:0.f,chest.w>0?chest.y/chest.w:0.f,foot.w,vp.Width,vp.Height,int(cameraLogged&&centerCamera.load()));}
 hr=rt.draw(dev,&world,&view,&proj);
 if(hr==S_FALSE){drawFailed();if(!offscreen){offscreen=true;log(WXL_LOG_WARN,"Mario mesh outside camera frustum; native body restored until mesh re-enters view.");}return;}
 if(offscreen&&hr==S_OK){offscreen=false;log(WXL_LOG_INFO,"Mario mesh re-entered camera frustum.");}
 if(hr!=S_OK){drawFailed();if(!(reportedDraw&1)){reportedDraw|=1;api->Log(WXL_LOG_WARN,"MarioWorldTest","Anchored draw failed: %08lx; keeping original model",static_cast<unsigned long>(hr));}return;}
 if(!(reportedDraw&2)){reportedDraw|=2;auto q=mario_render::clip(player,c::GetViewProj());api->Log(WXL_LOG_INFO,"MarioWorldTest","First anchored draw submitted. Player=(%.2f,%.2f,%.2f), facing=%.3f, clip=(%.3f,%.3f,%.3f,%.3f), scale=%.2f",player.x,player.y,player.z,facing,q.x,q.y,q.z,q.w,mario_model::scale);}
 if(hideEnabled.load()&&hideHook&&model){lastGoodDraw=GetTickCount();hideModel=model;}else restoreModel();

 if(controllerActive&&!authority){auto intent=driver.step(controls,u,facing,dt,falling,allowed);if(driver.armed){drive(intent,controls);if(!controlLogged&&(intent.forward||intent.left||intent.right||intent.jump)){controlLogged=true;log(WXL_LOG_INFO,"First controller-driven native movement request (libsm64 velocity -> WoW bindings).");}}}
 if(hiddenCount.load()!=lastLoggedHidden&&!hideReported){hideReported=true;api->Log(WXL_LOG_INFO,"MarioWorldTest","Native body world-queue suppression observed (%u calls).",hiddenCount.load()-lastLoggedHidden);}
 }catch(...){log(WXL_LOG_ERROR,"Mario form stopped after exception; restoring native model.");end();failedStart=true;}
}

}
extern "C" const WXL_PluginInfo* __cdecl WXL_Query(){static const WXL_PluginInfo info{sizeof(WXL_PluginInfo),WXL_API_VERSION,"MarioWorldTest",801,WXL_CLIENT_BUILD};return &info;}
extern "C" int __cdecl WXL_Load(const WXL_Api* a){if(!a||a->apiVersion!=WXL_API_VERSION||a->structSize<offsetof(WXL_Api,UiButton)+sizeof(a->UiButton)||!a->Subscribe||!a->Log)return 0;api=a;
 if(a->HookAttachByName)cameraHook=a->HookAttachByName(c::kBuildMatricesPoint,reinterpret_cast<void*>(&buildCamera),reinterpret_cast<void**>(&originalCamera),WXL_HOOK_DEFAULT_PRIORITY)!=0;
 if(!cameraHook)log(WXL_LOG_WARN,"Camera framing hook unavailable; native camera retained.");
 if(a->HookAttachByName)hideHook=a->HookAttachByName("M2.IsDrawable",reinterpret_cast<void*>(&drawable),reinterpret_cast<void**>(&originalDrawable),WXL_HOOK_DEFAULT_PRIORITY)!=0;
 a->Subscribe(static_cast<uint32_t>(Event::OnWorldEnter),enter,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldLeave),leave,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnDeviceLost),lost,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldSceneEnd),render,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnInput),input,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnFrame),onFrame,nullptr);if(a->UiAddPanel&&a->UiText&&a->UiButton)a->UiAddPanel("Mario Player Model v0.8.1",panel,nullptr);
 log(WXL_LOG_INFO,"v0.8.1 PLAYER MODEL loaded; heirloom activates anchored Mario. Opt-in Stratholme server physics lease; normal adapter outside pilot. Ctrl+F8 restores or retries.");if(!hideHook)log(WXL_LOG_WARN,"Scoped body suppression hook unavailable; original model remains visible.");return 1;}
