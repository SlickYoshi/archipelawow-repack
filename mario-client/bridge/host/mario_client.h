// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mario_bridge.h"
#ifdef __cplusplus
extern "C" {
#endif
// Host contract: one owner thread. Host must supply actual focus, enrollment,
// approved map and control state. This is not a server authentication mechanism.
#if defined(_WIN32) && defined(MC_BUILD_DLL)
#define MC_API __declspec(dllexport)
#elif defined(_WIN32) && defined(MC_USE_DLL)
#define MC_API __declspec(dllimport)
#else
#define MC_API
#endif
#define MC_ABI_VERSION 1u
enum {MC_FOCUS=1, MC_ENROLLED=2, MC_APPROVED_MAP=4, MC_CAN_MOVE=8, MC_MENU=16};
enum {MC_UP=0x0001,MC_DOWN=0x0002,MC_LEFT=0x0004,MC_RIGHT=0x0008,MC_START=0x0010,MC_BACK=0x0020,MC_LB=0x0100,MC_RB=0x0200,MC_A=0x1000,MC_B=0x2000,MC_X=0x4000,MC_Y=0x8000};
enum {MC_INTERACT=1,MC_POWER=2,MC_SECONDARY=4,MC_PREV_TARGET=8,MC_NEXT_TARGET=16,MC_ACTION_UP=32,MC_ACTION_DOWN=64,MC_ACTION_LEFT=128,MC_ACTION_RIGHT=256,MC_MAP=512,MC_GAME_MENU=1024,MC_CONFIRM=2048,MC_CANCEL=4096};
typedef struct {int16_t lx,ly,rx,ry;uint16_t buttons;uint8_t lt,rt,connected,reserved;} MCPad;
typedef struct {float left_deadzone,right_deadzone,yaw_speed,pitch_speed;uint8_t trigger_threshold,controller_index,reserved[2];} MCConfig;
typedef struct {MBInput motion;float yaw_delta,pitch_delta;uint32_t actions;uint8_t active,connected,reserved[2];} MCFrame;
MC_API uint32_t mc_abi_version(void);
MC_API int mc_configure(MCConfig config);
MC_API void mc_reset_input(void);
// Native controller read; returns 1 if connected, 0 if unavailable/disconnected.
// On non-Windows, reports disconnected (synthetic input uses mc_map_input).
MC_API int mc_poll(MCPad* pad);
// Converts raw states to movement and rising-edge semantic actions. No game calls.
// On focus gain/reconnect or menu transitions suppress held buttons until released.
MC_API int mc_map_input(MCPad pad,uint32_t context,float seconds,float camera_yaw,MCFrame* out);
// Combines mapped input with bridge; inactive contexts never advance simulation.
// Menu mode pauses local simulation; the real host must handle server corrections.
MC_API int mc_tick(MCPad pad,uint32_t context,float seconds,float camera_yaw,MCFrame* frame,MBUpdate* update);
// Host requests a bounded vibration pulse after an authoritative combat event.
// Call mc_poll regularly, mc_stop_vibration on focus loss and before shutdown.
MC_API int mc_vibrate(uint16_t left,uint16_t right,uint32_t milliseconds);
MC_API void mc_stop_vibration(void);
#ifdef __cplusplus
}
#endif
