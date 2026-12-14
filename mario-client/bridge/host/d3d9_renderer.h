// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mario_client.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d9.h>
// Call only inside host's active world rendering pass, on its owning thread.
// Matrices are D3D row-vector matrices in Warcraft world XYZ; mesh is world-space.
// No hooks, device discovery, character hiding, Present or BeginScene calls.
extern "C" {
MC_API unsigned mc_d3d9_build(void);
// S_FALSE if every triangle is outside the supplied camera clip volume.
MC_API HRESULT mc_d3d9_draw_anchored(IDirect3DDevice9* device,const D3DMATRIX* world,const D3DMATRIX* view,const D3DMATRIX* projection);
MC_API HRESULT mc_d3d9_draw(IDirect3DDevice9* device,const D3DMATRIX* view,const D3DMATRIX* projection);
// Late-scene diagnostics: 0 = independent inset, 1 = world-projected mesh, no depth.
// Returns S_FALSE when the mesh projects entirely outside the diagnostic viewport.
MC_API HRESULT mc_d3d9_draw_screen(IDirect3DDevice9* device,const D3DMATRIX* viewProjection,unsigned mode);
MC_API void mc_d3d9_release(); // before device reset, session change or unload
}
#endif
