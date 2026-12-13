// SPDX-License-Identifier: GPL-3.0-or-later
// Local render experiment for a private test client. Never moves the WoW player or sends packets.
#include <windows.h>
#include <bcrypt.h>
#include <d3d9.h>
#include <wxl/PluginApi.h>
#include "engine/events/Event.hpp"
#include "game/Camera.hpp"
#include "game/World.hpp"
#include "game/Pick.hpp"
#include "game/Script.hpp"
// WinUser.h defines MB_OK for MessageBox. The bridge uses the same name
// for its zero-valued success enum. This translation unit does not use MessageBox.
#ifdef MB_OK
#undef MB_OK
#endif
#include "mario_client.h"
#include "terrain_patch.h"
#include "weapon_trigger.h"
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
unsigned reportedDraw=0,reportedScreen=0;
bool inset=true,lateWorld=false,haveVP=false; D3DMATRIX lastVP{}; MBVec3 center{},spawn{}; MBState state{};
float yaw=0; std::chrono::steady_clock::time_point last;
struct Runtime {
 HMODULE sm=nullptr,bridge=nullptr,host=nullptr;
 decltype(&mb_abi_version) abi=nullptr; decltype(&mb_open) open=nullptr; decltype(&mb_close) close=nullptr; decltype(&mb_update) update=nullptr; decltype(&mb_correct) correct=nullptr; decltype(&mb_set_metal) setMetal=nullptr; decltype(&mb_suspend_input) suspend=nullptr;
 decltype(&mc_abi_version) cabi=nullptr; decltype(&mc_poll) poll=nullptr; decltype(&mc_map_input) map=nullptr; decltype(&mc_reset_input) reset=nullptr; decltype(&mc_stop_vibration) stop=nullptr;
 using Draw=HRESULT(__cdecl*)(IDirect3DDevice9*,const D3DMATRIX*,const D3DMATRIX*); using Release=void(__cdecl*)(); Draw draw=nullptr; Release release=nullptr;
 using ScreenDraw=HRESULT(__cdecl*)(IDirect3DDevice9*,const D3DMATRIX*,unsigned); ScreenDraw screen=nullptr;
 bool ready=false,tried=false;
} rt;
void log(int level,const char* msg){api->Log(level,"MarioWorldTest","%s",msg);}
std::filesystem::path root(){wchar_t b[32768]{}; DWORD n=GetModuleFileNameW(nullptr,b,32768);if(!n||n==32768)throw std::runtime_error("Cannot resolve game path");return std::filesystem::path(b).parent_path();}
template<class T> bool bind(T& dst,HMODULE h,const char* name){dst=reinterpret_cast<T>(GetProcAddress(h,name));return dst!=nullptr;}
bool load(){if(rt.tried)return rt.ready;rt.tried=true;auto dir=root()/L"MarioRuntime";
 auto dll=[&](const wchar_t* n){auto path=dir/n;auto h=LoadLibraryExW(path.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);if(!h){DWORD err=GetLastError();api->Log(WXL_LOG_ERROR,"MarioWorldTest","DLL load failed: %ls (Win32 %lu)",n,static_cast<unsigned long>(err));}else api->Log(WXL_LOG_INFO,"MarioWorldTest","DLL loaded: %ls",n);return h;};
 rt.sm=dll(L"sm64.dll"); if(!rt.sm)return false;rt.bridge=dll(L"libmario_bridge.dll");if(!rt.bridge)return false;rt.host=dll(L"libmario_client_host.dll");if(!rt.host)return false;
 #define B(field,h,name) if(!bind(rt.field,rt.h,#name)){api->Log(WXL_LOG_ERROR,"MarioWorldTest","Missing export: %s",#name);return false;}
 B(abi,bridge,mb_abi_version); B(open,bridge,mb_open);B(close,bridge,mb_close);B(update,bridge,mb_update);B(correct,bridge,mb_correct);B(setMetal,bridge,mb_set_metal);B(suspend,bridge,mb_suspend_input);
 B(cabi,host,mc_abi_version);B(poll,host,mc_poll);B(map,host,mc_map_input);B(reset,host,mc_reset_input);B(stop,host,mc_stop_vibration);B(draw,host,mc_d3d9_draw);B(screen,host,mc_d3d9_draw_screen);B(release,host,mc_d3d9_release);
 #undef B
 auto b=rt.abi(), h=rt.cabi();api->Log(WXL_LOG_INFO,"MarioWorldTest","Native ABI bridge=%u host=%u",static_cast<unsigned>(b),static_cast<unsigned>(h));return rt.ready=b==MB_ABI_VERSION&&h==MC_ABI_VERSION;
}
bool validRom(std::vector<uint8_t>& bytes){
 std::ifstream f(root()/L"MarioRuntime"/L"baserom.us.z64",std::ios::binary|std::ios::ate);if(!f||f.tellg()!=8388608)return false;bytes.resize(8388608);f.seekg(0);if(!f.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;DWORD len=0,n=0;unsigned char digest[20]{};bool ok=false;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA1_ALGORITHM,nullptr,0)<0)return false;
 if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&len),sizeof(len),&n,0)>=0&&len>0&&len<100000){std::vector<uint8_t> obj(len);if(BCryptCreateHash(alg,&hash,obj.data(),len,nullptr,0,0)>=0){ok=BCryptHashData(hash,bytes.data(),static_cast<ULONG>(bytes.size()),0)>=0&&BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;BCryptDestroyHash(hash);}}
 BCryptCloseAlgorithmProvider(alg,0);constexpr unsigned char expected[]={0x9b,0xef,0x11,0x28,0x71,0x7f,0x95,0x81,0x71,0xa4,0xaf,0xac,0x3e,0xd7,0x8e,0xe2,0xbb,0x4e,0x86,0xce};return ok&&std::memcmp(digest,expected,sizeof(digest))==0;
}
void end(){if(!active)return;rt.stop();rt.reset();rt.release();rt.close();active=false;metal=false;haveVP=false;reportedScreen=0;log(WXL_LOG_INFO,"Local Mario stopped; WoW character unchanged.");}
bool sameThread(){return ownerThread==0||ownerThread==GetCurrentThreadId();}
void __cdecl enter(void*,const void* raw){enterSeen=true;++generation;auto a=static_cast<const WorldEnterArgs*>(raw);api->Log(WXL_LOG_INFO,"MarioWorldTest","World enter: map=%u",a?a->mapId:0xffffffffu);}
void __cdecl leave(void*,const void*){inWorld=false;enterSeen=false;gearShown=false;++generation;request=false;keyHeld=false;log(WXL_LOG_INFO,"World leave received.");if(sameThread())end();}
void __cdecl lost(void*,const void*){if(sameThread()&&rt.ready)rt.release();}
float cameraYaw(){auto m=c::GetView();float x=m[2],y=m[6];if(std::isfinite(x)&&std::isfinite(y)&&std::hypot(x,y)>.001f)return std::atan2(y,x);return yaw;}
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
void clearPlayer(){end();playerGuid=0;playerMap=-1;lastGearPoll=0;weapon.reset();gearShown=false;inWorld=false;luaWarning=false;}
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
void pollWeapon(){auto now=GetTickCount64();if(lastGearPoll&&now-lastGearPoll<250)return;lastGearPoll=now;uint32_t id=0;
 if(!readWeapon(id)){if(!luaWarning){log(WXL_LOG_WARN,"Main-hand item query unavailable; manual preview still works.");luaWarning=true;}return;}
 luaWarning=false;bool changed=!weapon.known||weapon.equipped!=mario_test::isMarioWeapon(id);weapon.observe(id);gearShown=weapon.equipped;
 if(changed)api->Log(WXL_LOG_INFO,"MarioWorldTest","Main-hand item=%u Mario weapon=%d",id,int(weapon.equipped));
}
bool start(){log(WXL_LOG_INFO,"Spawn attempt started.");if(!load()){log(WXL_LOG_ERROR,"Missing/incompatible MarioRuntime libraries; check install and restart.");return false;}std::vector<uint8_t> rom;if(!validRom(rom)){log(WXL_LOG_ERROR,"Missing or wrong US ROM in MarioRuntime.");return false;}
 log(WXL_LOG_INFO,"ROM SHA1 verified.");auto guid=w::ActivePlayerGuid();if(!guid){log(WXL_LOG_WARN,"No active player GUID; try again after login.");return false;}auto unit=w::ResolveObject(guid,w::kTypeMaskPlayer);if(!unit){log(WXL_LOG_WARN,"Active player object unavailable.");return false;}float p[3];w::UnitPosition(unit,p);yaw=cameraYaw();center={p[0]+3*std::cos(yaw),p[1]+3*std::sin(yaw),p[2]};if(!mario_test::finite(center)){log(WXL_LOG_WARN,"Nonfinite spawn position.");return false;}
 mario_test::Grid grid;for(int y=0;y<mario_test::Side;++y)for(int x=0;x<mario_test::Side;++x){auto pt=mario_test::point(center,x,y,{center.z,true});float a[]={pt.x,pt.y,center.z+4},b[]={pt.x,pt.y,center.z-4};w::WorldHit hit{};if(w::TraceLine(a,b,hit)&&std::isfinite(hit.pos.z))grid[y*mario_test::Side+x]={hit.pos.z,true};}
 auto mid=grid[(mario_test::Side/2)*mario_test::Side+mario_test::Side/2];if(!mid.valid){log(WXL_LOG_WARN,"No ground under test spawn; try open flat ground.");return false;}
 center.z=mid.z;spawn=center;spawn.z+=.4f;auto tri=mario_test::triangulate(center,grid);if(tri.size()<32){log(WXL_LOG_WARN,"Insufficient local terrain; use a flat open area.");return false;}
 if(rt.open(rom.data(),static_cast<uint32_t>(rom.size()),{center,50.f},tri.data(),static_cast<uint32_t>(tri.size()),spawn,yaw)!=MB_OK){log(WXL_LOG_ERROR,"libsm64 spawn failed.");return false;}
 // Prime geometry once, before the first frame (which may have a zero delta).
 MBUpdate prime{};MBInput idle{};idle.camera_yaw=yaw;
 if(rt.update(1.f/30.f,idle,&prime)!=MB_OK||!prime.steps){rt.close();log(WXL_LOG_ERROR,"Initial Mario simulation tick failed.");return false;}
 active=true;state=prime.state;reportedScreen=0;haveVP=false;last=std::chrono::steady_clock::now();rt.reset();api->Log(WXL_LOG_INFO,"MarioWorldTest","Local Mario spawned; %u sampled ground triangles; Ctrl+F8 stops, Ctrl+F9 toggles local Metal Cap.",static_cast<unsigned>(tri.size()));return true;
}
bool focused(){HWND h=GetForegroundWindow();DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId();}
bool key(int v){return (GetAsyncKeyState(v)&0x8000)!=0;}
void queue(const char* origin){if(!request.exchange(true)){requestAt=GetTickCount64();reportedPending=false;api->Log(WXL_LOG_INFO,"MarioWorldTest","Spawn toggle requested via %s",origin);}}
void pollHotkey(const char* origin){bool pressed=focused()&&key(VK_CONTROL)&&key(VK_F8);bool previous=keyHeld.exchange(pressed);if(pressed&&!previous)queue(origin);}
void __cdecl input(void*,const void* raw){if(!raw)return;auto a=static_cast<const InputArgs*>(raw);if((a->message==WM_KEYDOWN||a->message==WM_SYSKEYDOWN)&&a->wparam==VK_F8&&focused()&&key(VK_CONTROL)){if(!(a->lparam & (uintptr_t(1)<<30))&&!keyHeld.exchange(true))queue("OnInput Ctrl+F8");}else if((a->message==WM_KEYUP||a->message==WM_SYSKEYUP)&&a->wparam==VK_F8)keyHeld=false;}
void __cdecl onFrame(void*,const void*){if(frameCount.fetch_add(1)==0)log(WXL_LOG_INFO,"Present callback received.");pollHotkey("Present Ctrl+F8");if(sameThread()&&active&&GetTickCount64()-lastSceneTick.load()>3000){clearPlayer();log(WXL_LOG_INFO,"World scene inactive; local preview stopped.");}if(request.load()&&GetTickCount64()-requestAt.load()>2000&&!reportedPending.exchange(true))api->Log(WXL_LOG_WARN,"MarioWorldTest","Request pending: inWorld=%d sceneCallbacks=%u sceneDepth=%d overlay=%d",int(inWorld.load()),sceneCount.load(),int(hasDepth.load()),api->UiIsOpen?api->UiIsOpen():0);}
void __cdecl panel(void*){api->UiText("Local test only; does not move your WoW character.");api->UiText(inWorld.load()?"Live player confirmed.":"Waiting for live player.");api->UiText(gearShown.load()?"Mario main-hand weapon equipped.":"No Mario main-hand weapon detected.");api->UiText(sceneCount.load()?"World scene callback received.":"Waiting for world scene callback.");api->UiText(hasDepth.load()?"Scene depth available.":"Scene depth not yet available.");if(api->UiButton("Toggle local Mario (close overlay afterwards)"))queue("F9 overlay button");
 api->UiText(inset?"Independent model preview: ON (top right)":"Independent model preview: OFF");
 if(api->UiButton("Toggle independent model preview")){inset=!inset;reportedScreen=0;}
 api->UiText(lateWorld?"Late world projection: ON (no occlusion, debug only)":"Late world projection: OFF");
 if(api->UiButton("Toggle late world projection (debug)")){lateWorld=!lateWorld;reportedScreen=0;}
}
struct DepthGuard{IDirect3DDevice9* d;IDirect3DSurface9* old=nullptr;bool changed=false;~DepthGuard(){if(changed)d->SetDepthStencilSurface(old);if(old)old->Release();}};
void __cdecl render(void*,const void* raw){
 if(!raw)return;auto a=static_cast<const WorldSceneEndArgs*>(raw);hasDepth=a->sceneDepth!=nullptr;
 if(sceneCount.fetch_add(1)==0)api->Log(WXL_LOG_INFO,"MarioWorldTest","World scene callback received: device=%p depth=%p",a->device,a->sceneDepth);
 lastSceneTick=GetTickCount64();
 struct SceneHeartbeat {~SceneHeartbeat(){lastSceneTick=GetTickCount64();}} heartbeat;
 if(!ownerThread)ownerThread=GetCurrentThreadId();if(!sameThread()){if(request.load()&&!reportedPending.exchange(true))log(WXL_LOG_WARN,"World scene callback on unexpected thread; request not executed.");return;}
 if(currentGeneration!=generation.load()){clearPlayer();currentGeneration=generation.load();prevMetal=false;reportedDraw=0;}
 try{
 if(!livePlayer())return;
 pollWeapon();
 bool focus=focused(),ctrl=focus&&key(VK_CONTROL),cap=ctrl&&key(VK_F9);bool overlay=api->UiIsOpen&&api->UiIsOpen();
 if(focus&&!overlay&&(request.load()||weapon.pending)){bool manual=request.exchange(false),action=false;bool wanted=weapon.desired(manual,active,action);if(action){if(!wanted)end();else if(!active)start();reportedDraw=0;}}
 if(!active){prevMetal=cap;return;}if(cap&&!prevMetal&&!overlay){metal=!metal;rt.setMetal(metal);}prevMetal=cap;
 auto now=std::chrono::steady_clock::now();float dt=std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f);last=now;yaw=cameraYaw();
 MCPad pad{};MCFrame frame{};rt.poll(&pad); // SDK context flags authorize only this local simulation, never a server character.
 rt.map(pad,(focus&&!overlay)?15u:0u,dt,yaw,&frame);
 if(frame.active){frame.motion.camera_yaw=yaw;MBUpdate u{};if(rt.update(dt,frame.motion,&u)!=MB_OK){end();return;}state=u.state;for(unsigned i=0;i<u.event_count;++i)api->Log(WXL_LOG_DEBUG,"MarioWorldTest","Local attack %u tick %u",u.events[i].kind,u.events[i].tick);}
 else {rt.suspend();if(focus&&!overlay&&!pad.connected){MBUpdate u{};MBInput input{};input.camera_yaw=yaw;if(rt.update(dt,input,&u)!=MB_OK){end();return;}state=u.state;}}
 if(!mario_test::within(center,state.position)){if(rt.correct(spawn,yaw)!=MB_OK){end();return;}state.position=spawn;return;}
 if(!a->device||!a->sceneDepth){if(!(reportedDraw&1)){log(WXL_LOG_WARN,"Mario spawned but no device/scene depth; drawing deferred.");reportedDraw|=1;}return;}
 auto dev=static_cast<IDirect3DDevice9*>(a->device);DepthGuard guard{dev};HRESULT depthHr=dev->GetDepthStencilSurface(&guard.old);if(FAILED(depthHr)&&depthHr!=D3DERR_NOTFOUND){if(!(reportedDraw&2)){api->Log(WXL_LOG_WARN,"MarioWorldTest","GetDepthStencilSurface failed: %08lx",static_cast<unsigned long>(depthHr));reportedDraw|=2;}return;}HRESULT setHr=dev->SetDepthStencilSurface(static_cast<IDirect3DSurface9*>(a->sceneDepth));if(FAILED(setHr)){if(!(reportedDraw&4)){api->Log(WXL_LOG_WARN,"MarioWorldTest","SetDepthStencilSurface failed: %08lx",static_cast<unsigned long>(setHr));reportedDraw|=4;}return;}guard.changed=true;
 D3DMATRIX view{},proj{};std::memcpy(&view,c::GetView(),sizeof(view));std::memcpy(&proj,c::GetProjection(),sizeof(proj));
 std::memcpy(&lastVP,c::GetViewProj(),sizeof(lastVP));haveVP=true;
 if(!(reportedDraw&64)){
  auto q=mario_render::clip({state.position.x,state.position.y,state.position.z+1.f},&lastVP.m[0][0]);
  D3DVIEWPORT9 vp{};dev->GetViewport(&vp); IDirect3DSurface9* target=nullptr;IDirect3DSurface9* back=nullptr;
  dev->GetRenderTarget(0,&target);dev->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back);
  api->Log(WXL_LOG_INFO,"MarioWorldTest","Projection: pos=(%.2f,%.2f,%.2f) clip=(%.3f,%.3f,%.3f,%.3f) viewport=%ux%u targetIsBackbuffer=%d",state.position.x,state.position.y,state.position.z,q.x,q.y,q.z,q.w,vp.Width,vp.Height,int(target&&target==back));
  if(target)target->Release();if(back)back->Release();reportedDraw|=64;
 }
 for(int i=0;i<4;++i)for(int j=0;j<4;++j)if(!std::isfinite(view.m[i][j])||!std::isfinite(proj.m[i][j])){if(!(reportedDraw&8)){log(WXL_LOG_WARN,"Nonfinite camera matrix; draw deferred.");reportedDraw|=8;}return;}
 HRESULT hr=rt.draw(dev,&view,&proj);if(hr==E_FAIL&&!(reportedDraw&16)){log(WXL_LOG_WARN,"Renderer returned E_FAIL (mesh/atlas not ready or invalid).");reportedDraw|=16;}if(SUCCEEDED(hr)&&!(reportedDraw&32)){log(WXL_LOG_INFO,"First Mario D3D9 draw submitted successfully.");reportedDraw|=32;}if(FAILED(hr)&&hr!=E_FAIL&&!(reportedDraw&128)){reportedDraw|=128;api->Log(WXL_LOG_ERROR,"MarioWorldTest","D3D9 draw failed: %08lx",static_cast<unsigned long>(hr));/* Keep simulation alive for independent rendering diagnostics. */}
 }catch(...){log(WXL_LOG_ERROR,"Mario local preview stopped after an exception.");end();}
}
void __cdecl lateRender(void*,const void* raw){
 if(!active||!sameThread()||!raw||!rt.ready||GetTickCount64()-lastSceneTick.load()>1500)return;
 auto d=static_cast<IDirect3DDevice9*>(static_cast<const EndSceneArgs*>(raw)->device);if(!d)return;
 IDirect3DSurface9 *target=nullptr,*back=nullptr;d->GetRenderTarget(0,&target);d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&back);
 bool match=target&&target==back;if(target)target->Release();if(back)back->Release();
 if(!match){if(!(reportedScreen&1)){log(WXL_LOG_WARN,"Late diagnostic skipped: EndScene target is not the backbuffer.");reportedScreen|=1;}return;}
 if(inset){auto hr=rt.screen(d,nullptr,0);if(!(reportedScreen&2)){api->Log(WXL_LOG_INFO,"MarioWorldTest","Independent model preview draw: hr=%08lx",static_cast<unsigned long>(hr));reportedScreen|=2;}}
 if(lateWorld&&haveVP){auto hr=rt.screen(d,&lastVP,1);if(!(reportedScreen&4)){api->Log(WXL_LOG_INFO,"MarioWorldTest","Late world projection (no depth): hr=%08lx (1 means outside view)",static_cast<unsigned long>(hr));reportedScreen|=4;}}
}

}
extern "C" const WXL_PluginInfo* __cdecl WXL_Query(){static const WXL_PluginInfo info{sizeof(WXL_PluginInfo),WXL_API_VERSION,"MarioWorldTest",504,WXL_CLIENT_BUILD};return &info;}
extern "C" int __cdecl WXL_Load(const WXL_Api* a){if(!a||a->apiVersion!=WXL_API_VERSION||a->structSize<offsetof(WXL_Api,UiButton)+sizeof(a->UiButton)||!a->Subscribe||!a->Log)return 0;api=a;a->Subscribe(static_cast<uint32_t>(Event::OnWorldEnter),enter,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldLeave),leave,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnDeviceLost),lost,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldSceneEnd),render,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnEndScene),lateRender,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnInput),input,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnFrame),onFrame,nullptr);if(a->UiAddPanel&&a->UiText&&a->UiButton)a->UiAddPanel("Mario World Test",panel,nullptr);log(WXL_LOG_INFO,"v0.5.4 loaded; isolated render states and independent model preview. Mario heirloom auto-preview. Ctrl+F8 or F9 manual test. No player or server changes.");return 1;}
