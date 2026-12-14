// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
#if defined(_WIN32) && defined(MB_BUILD_DLL)
#define MB_API __declspec(dllexport)
#elif defined(_WIN32) && defined(MB_USE_DLL)
#define MB_API __declspec(dllimport)
#else
#define MB_API
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define MB_ABI_VERSION 1u
#define MB_MAX_EVENTS 8u
#define MB_MAX_VERTICES 3072u
#define MB_ATLAS_BYTES (704u*64u*4u)
typedef struct { float x,y,z; } MBVec3;
// All public coordinates: WoW world X/Y horizontal, Z up; yards.
typedef struct { MBVec3 v[3]; int16_t type, force; uint16_t terrain; } MBTriangle;
typedef struct { MBVec3 origin; float units_per_yard; } MBFrame;
// Yaw in radians from +world X toward +world Y; stick_x positive right, stick_y positive forward.
typedef struct { float camera_yaw, stick_x, stick_y; uint8_t jump, attack, crouch; } MBInput;
typedef struct { MBVec3 position, velocity; float facing; uint32_t tick, action, flags; int32_t anim_id; int16_t anim_frame, local_health; } MBState;
typedef struct { MBVec3 position, normal; float r,g,b,u,v; } MBVertex;
enum { MB_PUNCH=1, MB_KICK=2, MB_GROUND_POUND=3 };
typedef struct { uint32_t tick, kind; MBVec3 position; float facing; } MBAttackHint;
typedef struct { MBState state; uint32_t steps, event_count, dropped_time; MBAttackHint events[MB_MAX_EVENTS]; } MBUpdate;
enum { MB_OK=0, MB_INVALID=-1, MB_BUSY=-2, MB_NO_FLOOR=-3, MB_NOT_READY=-4, MB_INTERNAL=-5 };
// Single session per process. Call from one owning thread; do not concurrently call libsm64 elsewhere.
MB_API uint32_t mb_abi_version(void);
// Caller must supply a SHA-1 verified original US big-endian ROM; header/length are also checked here.
MB_API int mb_open(const uint8_t* rom, uint32_t size, MBFrame frame, const MBTriangle* triangles, uint32_t count, MBVec3 spawn, float yaw);
MB_API void mb_close(void);
// A map transition destroys Mario and rebuilds collision. Invalid parameters preserve the old scene; a failed spawn after replacement leaves no active Mario.
MB_API int mb_load_scene(MBFrame frame, const MBTriangle* triangles, uint32_t count, MBVec3 spawn, float yaw);
MB_API int mb_update(float seconds, MBInput input, MBUpdate* out);
// Clear queued presses/time and suppress stale attack hints on loss of control.
MB_API void mb_suspend_input(void);
// Authoritative corrections: recreate on map change; this API only corrects within current scene.
MB_API int mb_correct(MBVec3 position, float yaw);
// Cosmetic/physics input from server-owned aura state; does not grant WoW mitigation.
MB_API int mb_set_metal(uint8_t enabled);
MB_API int mb_set_water(float world_z, uint8_t enabled);
// Mesh vertices are in WoW world coordinates; triangle order preserved. Returns vertex count or negative error.
MB_API int mb_copy_mesh(MBVertex* out, uint32_t capacity);
MB_API int mb_copy_atlas(uint8_t* out, uint32_t capacity);
#ifdef __cplusplus
}
#endif
