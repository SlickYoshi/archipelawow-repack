// SPDX-License-Identifier: GPL-2.0-or-later
#include "d3d9_renderer.h"
#include <array>
#include <algorithm>
#include <cmath>
#ifdef _WIN32
namespace {
constexpr unsigned width=704,height=64,paddedWidth=1024;
struct Vertex {float x,y,z; DWORD color;float u,v;};
constexpr DWORD fvf=D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1;
IDirect3DTexture9* texture=nullptr;IDirect3DDevice9* owner=nullptr;
std::array<MBVertex,MB_MAX_VERTICES> mesh;
std::array<Vertex,MB_MAX_VERTICES> vertices;
std::array<uint8_t,MB_ATLAS_BYTES> atlas;
D3DMATRIX identity(){D3DMATRIX m{};m._11=m._22=m._33=m._44=1;return m;}
DWORD channel(float f){return DWORD(std::lround(std::clamp(std::isfinite(f)?f:0.f,0.f,1.f)*255));}
HRESULT upload(IDirect3DDevice9* d){
 if(owner!=d)mc_d3d9_release();if(texture)return S_OK;
 if(mb_copy_atlas(atlas.data(),uint32_t(atlas.size()))!=int(atlas.size()))return E_FAIL;
 DWORD flags=D3DLOCK_DISCARD; HRESULT hr=d->CreateTexture(paddedWidth,height,1,D3DUSAGE_DYNAMIC,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&texture,nullptr);
 if(FAILED(hr)){flags=0;hr=d->CreateTexture(paddedWidth,height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&texture,nullptr);}if(FAILED(hr))return hr;
 D3DLOCKED_RECT lock{};hr=texture->LockRect(0,&lock,nullptr,flags);if(FAILED(hr)){mc_d3d9_release();return hr;}
 for(unsigned y=0;y<height;++y){auto row=reinterpret_cast<DWORD*>(static_cast<unsigned char*>(lock.pBits)+y*lock.Pitch);for(unsigned x=0;x<paddedWidth;++x){auto s=&atlas[4*(y*width+std::min(x,width-1))];row[x]=x<width?D3DCOLOR_ARGB(s[3],s[0],s[1],s[2]):0;}}
 hr=texture->UnlockRect(0);if(FAILED(hr)){mc_d3d9_release();return hr;}owner=d;return S_OK;
}
// Explicit transform restoration supplements ALL state block restoration.
struct Guard{IDirect3DDevice9* d;IDirect3DStateBlock9* b=nullptr;D3DMATRIX w{},v{},p{};bool captured=false;
 HRESULT capture(){HRESULT hr=d->CreateStateBlock(D3DSBT_ALL,&b);if(FAILED(hr))return hr;if(FAILED(hr=b->Capture()))return hr;if(FAILED(hr=d->GetTransform(D3DTS_WORLD,&w)))return hr;if(FAILED(hr=d->GetTransform(D3DTS_VIEW,&v)))return hr;if(FAILED(hr=d->GetTransform(D3DTS_PROJECTION,&p)))return hr;captured=true;return S_OK;}
 ~Guard(){if(b){if(captured){b->Apply();d->SetTransform(D3DTS_WORLD,&w);d->SetTransform(D3DTS_VIEW,&v);d->SetTransform(D3DTS_PROJECTION,&p);}b->Release();}}};
}
extern "C" {
void mc_d3d9_release(){if(texture)texture->Release();texture=nullptr;owner=nullptr;}
HRESULT mc_d3d9_draw(IDirect3DDevice9* d,const D3DMATRIX* view,const D3DMATRIX* proj){if(!d||!view||!proj)return E_INVALIDARG;
 int n=mb_copy_mesh(mesh.data(),uint32_t(mesh.size()));if(n<=0||n%3||n>int(mesh.size()))return E_FAIL;
 for(int i=0;i<n;++i){auto& m=mesh[i];if(!std::isfinite(m.position.x)||!std::isfinite(m.position.y)||!std::isfinite(m.position.z)||!std::isfinite(m.u)||!std::isfinite(m.v))return E_FAIL;vertices[i]={m.position.x,m.position.y,m.position.z,D3DCOLOR_ARGB(255,channel(m.r),channel(m.g),channel(m.b)),m.u*float(width)/paddedWidth,m.v};}
 HRESULT hr=upload(d);if(FAILED(hr))return hr;Guard guard{d};if(FAILED(hr=guard.capture()))return hr;auto w=identity();
 #define MC_SET(expr) do{hr=(expr);if(FAILED(hr))return hr;}while(0)
 MC_SET(d->SetVertexShader(nullptr));MC_SET(d->SetPixelShader(nullptr));MC_SET(d->SetFVF(fvf));MC_SET(d->SetTransform(D3DTS_WORLD,&w));MC_SET(d->SetTransform(D3DTS_VIEW,view));MC_SET(d->SetTransform(D3DTS_PROJECTION,proj));
 MC_SET(d->SetRenderState(D3DRS_LIGHTING,FALSE));MC_SET(d->SetRenderState(D3DRS_ZENABLE,D3DZB_TRUE));MC_SET(d->SetRenderState(D3DRS_ZWRITEENABLE,TRUE));MC_SET(d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL));MC_SET(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));MC_SET(d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_FOGENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID));MC_SET(d->SetRenderState(D3DRS_COLORWRITEENABLE,15));
 MC_SET(d->SetTexture(0,texture));MC_SET(d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP));MC_SET(d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP));MC_SET(d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));MC_SET(d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));MC_SET(d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE));
 // Match upstream reference shader: mix(vertex RGB, atlas RGB, atlas alpha).
 MC_SET(d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0));MC_SET(d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE));MC_SET(d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_BLENDTEXTUREALPHA));MC_SET(d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE));MC_SET(d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE));MC_SET(d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1));MC_SET(d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE));MC_SET(d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE));MC_SET(d->SetTextureStageState(1,D3DTSS_ALPHAOP,D3DTOP_DISABLE));
 return d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,UINT(n/3),vertices.data(),sizeof(Vertex));
 #undef MC_SET
}
}
#endif
