// SPDX-License-Identifier: GPL-2.0-or-later
#include "d3d9_renderer.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
#include "render_projection.h"
#ifdef _WIN32
namespace {
constexpr unsigned width=704,height=64,paddedWidth=1024;
struct Vertex {float x,y,z; DWORD color;float u,v;};
struct ScreenVertex {float x,y,z,rhw; DWORD color;float u,v;};
struct ScreenTri {ScreenVertex v[3];float order;};
constexpr DWORD screenFvf=D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1;
constexpr DWORD fvf=D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1;
IDirect3DTexture9* texture=nullptr;IDirect3DDevice9* owner=nullptr;
std::array<MBVertex,MB_MAX_VERTICES> mesh;
std::array<Vertex,MB_MAX_VERTICES> vertices;
std::array<uint8_t,MB_ATLAS_BYTES> atlas;
std::array<ScreenVertex,MB_MAX_VERTICES> screenVertices;
std::array<ScreenTri,MB_MAX_VERTICES/3> triangles;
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
HRESULT renderState(IDirect3DDevice9* d,bool depth,DWORD vertexFvf){
 HRESULT hr;
 #define MC_SET(expr) do{hr=(expr);if(FAILED(hr))return hr;}while(0)
 MC_SET(d->SetVertexShader(nullptr));MC_SET(d->SetPixelShader(nullptr));MC_SET(d->SetFVF(vertexFvf));
 MC_SET(d->SetRenderState(D3DRS_STENCILENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_CLIPPLANEENABLE,0));MC_SET(d->SetRenderState(D3DRS_VERTEXBLEND,D3DVBF_DISABLE));MC_SET(d->SetRenderState(D3DRS_INDEXEDVERTEXBLENDENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_CLIPPING,TRUE));MC_SET(d->SetRenderState(D3DRS_COLORVERTEX,TRUE));MC_SET(d->SetRenderState(D3DRS_SPECULARENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_MULTISAMPLEMASK,0xffffffffu));MC_SET(d->SetRenderState(D3DRS_DEPTHBIAS,0));MC_SET(d->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,0));MC_SET(d->SetRenderState(D3DRS_WRAP0,0));
 MC_SET(d->SetRenderState(D3DRS_LIGHTING,FALSE));MC_SET(d->SetRenderState(D3DRS_ZENABLE,depth?D3DZB_TRUE:D3DZB_FALSE));MC_SET(d->SetRenderState(D3DRS_ZWRITEENABLE,depth?TRUE:FALSE));MC_SET(d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL));MC_SET(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));MC_SET(d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_FOGENABLE,FALSE));MC_SET(d->SetRenderState(D3DRS_FILLMODE,D3DFILL_SOLID));MC_SET(d->SetRenderState(D3DRS_COLORWRITEENABLE,15));
 MC_SET(d->SetTexture(0,texture));MC_SET(d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP));MC_SET(d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP));MC_SET(d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR));MC_SET(d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR));MC_SET(d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE));MC_SET(d->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,0));
 MC_SET(d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0));MC_SET(d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE));MC_SET(d->SetTextureStageState(0,D3DTSS_RESULTARG,D3DTA_CURRENT));MC_SET(d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_BLENDTEXTUREALPHA));MC_SET(d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE));MC_SET(d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE));MC_SET(d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1));MC_SET(d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE));MC_SET(d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE));MC_SET(d->SetTextureStageState(1,D3DTSS_ALPHAOP,D3DTOP_DISABLE));
 #undef MC_SET
 return S_OK;
}

}
extern "C" {
void mc_d3d9_release(){if(texture)texture->Release();texture=nullptr;owner=nullptr;}
unsigned mc_d3d9_build(){return 700;}
HRESULT mc_d3d9_draw_anchored(IDirect3DDevice9* d,const D3DMATRIX* world,const D3DMATRIX* view,const D3DMATRIX* proj){if(!d||!world||!view||!proj)return E_INVALIDARG;
 int n=mb_copy_mesh(mesh.data(),uint32_t(mesh.size()));if(n<=0||n%3||n>int(mesh.size()))return E_FAIL;
 for(int i=0;i<n;++i){auto& m=mesh[i];if(!std::isfinite(m.position.x)||!std::isfinite(m.position.y)||!std::isfinite(m.position.z)||!std::isfinite(m.u)||!std::isfinite(m.v))return E_FAIL;vertices[i]={m.position.x,m.position.y,m.position.z,D3DCOLOR_ARGB(255,channel(m.r),channel(m.g),channel(m.b)),m.u*float(width)/paddedWidth,m.v};}
 // A successful DrawPrimitiveUP is not evidence that the model is within the viewport.
 // Use exactly the three matrices supplied to D3D, including the player anchor.
 bool visible=false;
 auto projected=[&](int i){using namespace mario_render;return transform(transform(clip(mesh[i].position,&world->m[0][0]),&view->m[0][0]),&proj->m[0][0]);};
 for(int i=0;i<n;i+=3)if(mario_render::potentiallyVisible(projected(i),projected(i+1),projected(i+2))){visible=true;break;}
 if(!visible)return S_FALSE;
 HRESULT hr=upload(d);if(FAILED(hr))return hr;Guard guard{d};if(FAILED(hr=guard.capture()))return hr;
 if(FAILED(hr=renderState(d,true,fvf)))return hr;
 if(FAILED(hr=d->SetTransform(D3DTS_WORLD,world)))return hr;
 if(FAILED(hr=d->SetTransform(D3DTS_VIEW,view)))return hr;
 if(FAILED(hr=d->SetTransform(D3DTS_PROJECTION,proj)))return hr;
 return d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,UINT(n/3),vertices.data(),sizeof(Vertex));
}
HRESULT mc_d3d9_draw(IDirect3DDevice9* d,const D3DMATRIX* view,const D3DMATRIX* proj){auto w=identity();return mc_d3d9_draw_anchored(d,&w,view,proj);}
HRESULT mc_d3d9_draw_screen(IDirect3DDevice9* d,const D3DMATRIX* vp,unsigned mode){
 if(!d||mode>1||(mode==1&&!vp))return E_INVALIDARG;
 int n=mb_copy_mesh(mesh.data(),uint32_t(mesh.size()));if(n<=0||n%3||n>int(mesh.size()))return E_FAIL;
 D3DVIEWPORT9 viewport{};HRESULT hr=d->GetViewport(&viewport);if(FAILED(hr))return hr;
 using namespace mario_render;
 Viewport v{float(viewport.X),float(viewport.Y),float(viewport.Width),float(viewport.Height),viewport.MinZ,viewport.MaxZ};
 if(v.width<10||v.height<10)return E_FAIL;
 MBVec3 origin=mesh[0].position;
 float minX=1e9f,minY=1e9f,maxX=-1e9f,maxY=-1e9f;
 if(mode==0)for(int i=0;i<n;++i){auto p=portrait(mesh[i].position,origin);minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);}
 float size=std::min({180.f,v.width*.24f,v.height*.30f}),scale=size/std::max({maxX-minX,maxY-minY,.01f});
 unsigned count=0;
 for(int i=0;i<n;i+=3){ScreenTri t{};bool valid=true;
  for(int j=0;j<3;++j){const auto& m=mesh[i+j];Screen p{};float order=0;
   if(mode==0){auto a=portrait(m.position,origin);p={v.x+v.width-size*.65f-18.f+(a.x-(minX+maxX)*.5f)*scale,v.y+size*.65f+18.f-(a.y-(minY+maxY)*.5f)*scale,.5f,1.f};order=a.z;}
   else {auto a=clip(m.position,&vp->m[0][0]);if(!project(a,v,p)){valid=false;break;}order=p.z;}
   if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(order)||!std::isfinite(m.u)||!std::isfinite(m.v)){valid=false;break;}
   t.order+=order;t.v[j]={p.x,p.y,p.z,p.rhw,D3DCOLOR_ARGB(255,channel(m.r),channel(m.g),channel(m.b)),m.u*float(width)/paddedWidth,m.v};
  }
  if(!valid)continue;
  if(mode==1&&((t.v[0].x<v.x&&t.v[1].x<v.x&&t.v[2].x<v.x)||(t.v[0].x>v.x+v.width&&t.v[1].x>v.x+v.width&&t.v[2].x>v.x+v.width)||(t.v[0].y<v.y&&t.v[1].y<v.y&&t.v[2].y<v.y)||(t.v[0].y>v.y+v.height&&t.v[1].y>v.y+v.height&&t.v[2].y>v.y+v.height)))continue;
  triangles[count++]=t;
 }
 if(!count)return S_FALSE;
 std::sort(triangles.begin(),triangles.begin()+count,[](const ScreenTri& a,const ScreenTri& b){return a.order>b.order;});
 for(unsigned i=0;i<count;++i)for(unsigned j=0;j<3;++j)screenVertices[i*3+j]=triangles[i].v[j];
 if(FAILED(hr=upload(d)))return hr;Guard guard{d};if(FAILED(hr=guard.capture()))return hr;
 if(FAILED(hr=renderState(d,false,screenFvf)))return hr;
 return d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,count,screenVertices.data(),sizeof(ScreenVertex));
}
}
#endif
