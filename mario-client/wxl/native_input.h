// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <array>
#include <cstdint>
namespace mario_physics {
// Only ordinary keyboard input to the focused test client. No memory writes, packet
// fabrication, Lua security overrides or background input. Release every owned key.
struct NativeInput {
 HWND hwnd=nullptr; std::array<bool,256> held{}; bool failed=false;
 bool ownsFocus()const{DWORD pid=0;auto h=GetForegroundWindow();if(!h||h!=hwnd)return false;GetWindowThreadProcessId(h,&pid);return pid==GetCurrentProcessId();}
 bool set(WORD key,bool down){
  if(!key||key>=held.size())return false;if(held[key]==down)return true;
  if(down&&!ownsFocus())return false;
  // Don't take ownership of a key already physically held by the user.
  if(down&&(GetAsyncKeyState(key)&0x8000))return false;
  INPUT ev{};ev.type=INPUT_KEYBOARD;ev.ki.wVk=key;ev.ki.dwFlags=down?0:KEYEVENTF_KEYUP;ev.ki.dwExtraInfo=0x4D415249u;
  if(key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN||key==VK_INSERT||key==VK_DELETE||key==VK_HOME||key==VK_END||key==VK_PRIOR||key==VK_NEXT)ev.ki.dwFlags|=KEYEVENTF_EXTENDEDKEY;
  if(SendInput(1,&ev,sizeof(ev))!=1){failed=true;return false;}
  held[key]=down;
  // On focus loss the original game may never get the global key-up. Send only
  // a matching release to the original owned window, never a background press.
  if(!down&&!ownsFocus()&&hwnd&&IsWindow(hwnd)){LPARAM lp=1|(MapVirtualKeyW(key,MAPVK_VK_TO_VSC)<<16)|(1u<<30)|(1u<<31);if(ev.ki.dwFlags&KEYEVENTF_EXTENDEDKEY)lp|=1u<<24;PostMessageW(hwnd,WM_KEYUP,key,lp);}
  return true;
 }
 bool anyHeld()const{for(bool h:held)if(h)return true;return false;}
 void release(){for(unsigned i=1;i<held.size();++i)if(held[i])set(static_cast<WORD>(i),false);}
 bool attach(){auto h=GetForegroundWindow();DWORD pid=0;if(h)GetWindowThreadProcessId(h,&pid);if(!h||pid!=GetCurrentProcessId())return false;if(hwnd!=h){release();hwnd=h;}return ownsFocus();}
 bool pulse(WORD key){if(!key||key>=held.size()||held[key]||!ownsFocus()||(GetAsyncKeyState(key)&0x8000))return false;
  INPUT ev[2]{};for(auto& e:ev){e.type=INPUT_KEYBOARD;e.ki.wVk=key;e.ki.dwExtraInfo=0x4D415249u;}ev[1].ki.dwFlags=KEYEVENTF_KEYUP;
  if(key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN||key==VK_INSERT||key==VK_DELETE||key==VK_HOME||key==VK_END||key==VK_PRIOR||key==VK_NEXT){ev[0].ki.dwFlags|=KEYEVENTF_EXTENDEDKEY;ev[1].ki.dwFlags|=KEYEVENTF_EXTENDEDKEY;}
  UINT n=SendInput(2,ev,sizeof(INPUT));if(n==2)return true;if(n==1){held[key]=true;set(key,false);}failed=true;return false;
 }
};
}
