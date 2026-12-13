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
// WinUser.h defines MB_OK for MessageBox. The bridge uses the same name
// for its zero-valued success enum. This translation unit does not use MessageBox.
#ifdef MB_OK
#undef MB_OK
#endif
#include "mario_client.h"
#include "terrain_patch.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <chrono>
#include <atomic>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <stdexcept>
namespace {
using namespace wxl::events;
namespace w=wxl::game::world; namespace c=wxl::game::camera;
const WXL_Api* api=nullptr;
std::atomic<bool> inWorld{false}; std::atomic<unsigned> generation{0};
unsigned currentGeneration=0; DWORD ownerThread=0; bool active=false,metal=false,prevToggle=false,prevMetal=false; MBVec3 center{},spawn{}; MBState state{};
float yaw=0; std::chrono::steady_clock::time_point last;
struct Runtime {
 HMODULE sm=nullptr,bridge=nullptr,host=nullptr;
 decltype(&mb_abi_version) abi=nullptr; decltype(&mb_open) open=nullptr; decltype(&mb_close) close=nullptr; decltype(&mb_update) update=nullptr; decltype(&mb_correct) correct=nullptr; decltype(&mb_set_metal) setMetal=nullptr; decltype(&mb_suspend_input) suspend=nullptr;
 decltype(&mc_abi_version) cabi=nullptr; decltype(&mc_poll) poll=nullptr; decltype(&mc_map_input) map=nullptr; decltype(&mc_reset_input) reset=nullptr; decltype(&mc_stop_vibration) stop=nullptr;
 using Draw=HRESULT(__cdecl*)(IDirect3DDevice9*,const D3DMATRIX*,const D3DMATRIX*); using Release=void(__cdecl*)(); Draw draw=nullptr; Release release=nullptr;
 bool ready=false,tried=false;
} rt;
void log(int level,const char* msg){api->Log(level,"MarioWorldTest","%s",msg);}
std::filesystem::path root(){wchar_t b[32768]{}; DWORD n=GetModuleFileNameW(nullptr,b,32768);if(!n||n==32768)throw std::runtime_error("Cannot resolve game path");return std::filesystem::path(b).parent_path();}
template<class T> bool bind(T& dst,HMODULE h,const char* name){dst=reinterpret_cast<T>(GetProcAddress(h,name));return dst!=nullptr;}
bool load(){if(rt.tried)return rt.ready;rt.tried=true;auto dir=root()/L"MarioRuntime";
 auto dll=[&](const wchar_t* n){return LoadLibraryExW((dir/n).c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);};
 rt.sm=dll(L"sm64.dll"); if(!rt.sm)return false;rt.bridge=dll(L"libmario_bridge.dll");if(!rt.bridge)return false;rt.host=dll(L"libmario_client_host.dll");if(!rt.host)return false;
 #define B(field,h,name) if(!bind(rt.field,rt.h,#name))return false
 B(abi,bridge,mb_abi_version); B(open,bridge,mb_open);B(close,bridge,mb_close);B(update,bridge,mb_update);B(correct,bridge,mb_correct);B(setMetal,bridge,mb_set_metal);B(suspend,bridge,mb_suspend_input);
 B(cabi,host,mc_abi_version);B(poll,host,mc_poll);B(map,host,mc_map_input);B(reset,host,mc_reset_input);B(stop,host,mc_stop_vibration);B(draw,host,mc_d3d9_draw);B(release,host,mc_d3d9_release);
 #undef B
 return rt.ready=rt.abi()==MB_ABI_VERSION&&rt.cabi()==MC_ABI_VERSION;
}
bool validRom(std::vector<uint8_t>& bytes){
 std::ifstream f(root()/L"MarioRuntime"/L"baserom.us.z64",std::ios::binary|std::ios::ate);if(!f||f.tellg()!=8388608)return false;bytes.resize(8388608);f.seekg(0);if(!f.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;DWORD len=0,n=0;unsigned char digest[20]{};bool ok=false;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA1_ALGORITHM,nullptr,0)<0)return false;
 if(BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&len),sizeof(len),&n,0)>=0&&len>0&&len<100000){std::vector<uint8_t> obj(len);if(BCryptCreateHash(alg,&hash,obj.data(),len,nullptr,0,0)>=0){ok=BCryptHashData(hash,bytes.data(),static_cast<ULONG>(bytes.size()),0)>=0&&BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;BCryptDestroyHash(hash);}}
 BCryptCloseAlgorithmProvider(alg,0);constexpr unsigned char expected[]={0x9b,0xef,0x11,0x28,0x71,0x7f,0x95,0x81,0x71,0xa4,0xaf,0xac,0x3e,0xd7,0x8e,0xe2,0xbb,0x4e,0x86,0xce};return ok&&std::memcmp(digest,expected,sizeof(digest))==0;
}
void end(){if(!active)return;rt.stop();rt.reset();rt.release();rt.close();active=false;metal=false;log(WXL_LOG_INFO,"Local Mario stopped; WoW character unchanged.");}
bool sameThread(){return ownerThread==0||ownerThread==GetCurrentThreadId();}
void __cdecl enter(void*,const void*){inWorld=true;++generation;}
void __cdecl leave(void*,const void*){inWorld=false;++generation;if(sameThread())end();}
void __cdecl lost(void*,const void*){if(sameThread()&&rt.ready)rt.release();}
float cameraYaw(){auto m=c::GetView();float x=m[2],y=m[6];if(std::isfinite(x)&&std::isfinite(y)&&std::hypot(x,y)>.001f)return std::atan2(y,x);return yaw;}
bool start(){if(!load()){log(WXL_LOG_ERROR,"Missing/incompatible MarioRuntime libraries; check install and restart.");return false;}std::vector<uint8_t> rom;if(!validRom(rom)){log(WXL_LOG_ERROR,"Missing or wrong US ROM in MarioRuntime.");return false;}
 auto guid=w::ActivePlayerGuid();if(!guid)return false;auto unit=w::ResolveObject(guid,w::kTypeMaskPlayer);if(!unit)return false;float p[3];w::UnitPosition(unit,p);yaw=cameraYaw();center={p[0]+3*std::cos(yaw),p[1]+3*std::sin(yaw),p[2]};if(!mario_test::finite(center))return false;
 mario_test::Grid grid;for(int y=0;y<mario_test::Side;++y)for(int x=0;x<mario_test::Side;++x){auto pt=mario_test::point(center,x,y,{center.z,true});float a[]={pt.x,pt.y,center.z+4},b[]={pt.x,pt.y,center.z-4};w::WorldHit hit{};if(w::TraceLine(a,b,hit)&&std::isfinite(hit.pos.z))grid[y*mario_test::Side+x]={hit.pos.z,true};}
 auto mid=grid[(mario_test::Side/2)*mario_test::Side+mario_test::Side/2];if(!mid.valid){log(WXL_LOG_WARN,"No ground under test spawn; try open flat ground.");return false;}
 center.z=mid.z;spawn=center;spawn.z+=.4f;auto tri=mario_test::triangulate(center,grid);if(tri.size()<32){log(WXL_LOG_WARN,"Insufficient local terrain; use a flat open area.");return false;}
 if(rt.open(rom.data(),static_cast<uint32_t>(rom.size()),{center,50.f},tri.data(),static_cast<uint32_t>(tri.size()),spawn,yaw)!=MB_OK){log(WXL_LOG_ERROR,"libsm64 spawn failed.");return false;}
 active=true;state={};state.position=spawn;last=std::chrono::steady_clock::now();rt.reset();api->Log(WXL_LOG_INFO,"MarioWorldTest","Local Mario spawned; %u sampled ground triangles; Ctrl+F8 stops, Ctrl+F9 toggles local Metal Cap.",static_cast<unsigned>(tri.size()));return true;
}
bool focused(){HWND h=GetForegroundWindow();DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId();}
bool key(int v){return (GetAsyncKeyState(v)&0x8000)!=0;}
struct DepthGuard{IDirect3DDevice9* d;IDirect3DSurface9* old=nullptr;bool changed=false;~DepthGuard(){if(changed)d->SetDepthStencilSurface(old);if(old)old->Release();}};
void __cdecl render(void*,const void* raw){
 if(!raw)return;if(!ownerThread)ownerThread=GetCurrentThreadId();if(!sameThread())return;
 if(currentGeneration!=generation.load()){end();currentGeneration=generation.load();prevToggle=prevMetal=false;}
 if(!inWorld.load())return;auto a=static_cast<const WorldSceneEndArgs*>(raw);if(!a->device||!a->sceneDepth)return;
 try{
 bool focus=focused(),ctrl=focus&&key(VK_CONTROL),toggle=ctrl&&key(VK_F8),cap=ctrl&&key(VK_F9);bool overlay=api->UiIsOpen&&api->UiIsOpen();
 if(toggle&&!prevToggle&&!overlay){if(active)end();else start();}prevToggle=toggle;
 if(!active){prevMetal=cap;return;}if(cap&&!prevMetal&&!overlay){metal=!metal;rt.setMetal(metal);}prevMetal=cap;
 auto now=std::chrono::steady_clock::now();float dt=std::clamp(std::chrono::duration<float>(now-last).count(),0.f,.1f);last=now;yaw=cameraYaw();
 MCPad pad{};MCFrame frame{};rt.poll(&pad); // SDK context flags authorize only this local simulation, never a server character.
 rt.map(pad,(focus&&!overlay)?15u:0u,dt,yaw,&frame);
 if(frame.active){frame.motion.camera_yaw=yaw;MBUpdate u{};if(rt.update(dt,frame.motion,&u)!=MB_OK){end();return;}state=u.state;for(unsigned i=0;i<u.event_count;++i)api->Log(WXL_LOG_DEBUG,"MarioWorldTest","Local attack %u tick %u",u.events[i].kind,u.events[i].tick);}
 else {rt.suspend();if(focus&&!overlay&&!pad.connected){MBUpdate u{};MBInput input{};input.camera_yaw=yaw;if(rt.update(dt,input,&u)!=MB_OK){end();return;}state=u.state;}}
 if(!mario_test::within(center,state.position)){if(rt.correct(spawn,yaw)!=MB_OK){end();return;}state.position=spawn;return;}
 auto dev=static_cast<IDirect3DDevice9*>(a->device);DepthGuard guard{dev};HRESULT depthHr=dev->GetDepthStencilSurface(&guard.old);if(FAILED(depthHr)&&depthHr!=D3DERR_NOTFOUND)return;if(FAILED(dev->SetDepthStencilSurface(static_cast<IDirect3DSurface9*>(a->sceneDepth))))return;guard.changed=true;
 D3DMATRIX view{},proj{};std::memcpy(&view,c::GetView(),sizeof(view));std::memcpy(&proj,c::GetProjection(),sizeof(proj));
 for(int i=0;i<4;++i)for(int j=0;j<4;++j)if(!std::isfinite(view.m[i][j])||!std::isfinite(proj.m[i][j]))return;
 HRESULT hr=rt.draw(dev,&view,&proj);if(FAILED(hr)&&hr!=E_FAIL){api->Log(WXL_LOG_ERROR,"MarioWorldTest","D3D9 draw failed: %08lx",static_cast<unsigned long>(hr));end();}
 }catch(...){log(WXL_LOG_ERROR,"Mario local preview stopped after an exception.");end();}
}
}
extern "C" const WXL_PluginInfo* __cdecl WXL_Query(){static const WXL_PluginInfo info{sizeof(WXL_PluginInfo),WXL_API_VERSION,"MarioWorldTest",500,WXL_CLIENT_BUILD};return &info;}
extern "C" int __cdecl WXL_Load(const WXL_Api* a){if(!a||a->apiVersion!=WXL_API_VERSION||a->structSize<offsetof(WXL_Api,UiIsOpen)+sizeof(a->UiIsOpen)||!a->Subscribe||!a->Log)return 0;api=a;a->Subscribe(static_cast<uint32_t>(Event::OnWorldEnter),enter,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldLeave),leave,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnDeviceLost),lost,nullptr);a->Subscribe(static_cast<uint32_t>(Event::OnWorldSceneEnd),render,nullptr);log(WXL_LOG_INFO,"Loaded; Ctrl+F8 starts local render test in-world. No player or server changes.");return 1;}
