// Test double declarations only. Production builds use upstream libsm64.h.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct SM64Surface {int16_t type,force;uint16_t terrain;int32_t vertices[3][3];};
struct SM64MarioInputs {float camLookX,camLookZ,stickX,stickY;uint8_t buttonA,buttonB,buttonZ;};
struct SM64MarioState {float position[3],velocity[3],faceAngle,forwardVelocity;int16_t health;uint32_t action;int32_t animID;int16_t animFrame;uint32_t flags,particleFlags;int16_t invincTimer;};
struct SM64MarioGeometryBuffers {float *position,*normal,*color,*uv;uint16_t numTrianglesUsed;};
enum {SM64_TEXTURE_WIDTH=704,SM64_TEXTURE_HEIGHT=64,SM64_GEO_MAX_TRIANGLES=1024};
void sm64_global_init(const uint8_t*,uint8_t*);void sm64_global_terminate();void sm64_static_surfaces_load(const SM64Surface*,uint32_t);
float sm64_surface_find_floor_height(float,float,float);int32_t sm64_mario_create(float,float,float);void sm64_mario_delete(int32_t);
void sm64_mario_tick(int32_t,const SM64MarioInputs*,SM64MarioState*,SM64MarioGeometryBuffers*);
void sm64_set_mario_faceangle(int32_t,float);void sm64_set_mario_position(int32_t,float,float,float);void sm64_set_mario_velocity(int32_t,float,float,float);void sm64_set_mario_forward_velocity(int32_t,float);void sm64_set_mario_water_level(int32_t,int);void sm64_set_mario_state(int32_t,uint32_t);
#ifdef __cplusplus
}
#endif
