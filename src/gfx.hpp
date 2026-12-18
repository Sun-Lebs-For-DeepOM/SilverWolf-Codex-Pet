#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <string>
#include <stdexcept>
#include <cstdio>
#include <vector>
#include <memory>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <psapi.h>
using Microsoft::WRL::ComPtr;
using namespace std;
static void checkHR(HRESULT h,int line){if(FAILED(h)){char msg[128];snprintf(msg,sizeof(msg),"Graphics operation at line %d failed (0x%08lX)",line,(long)h);throw runtime_error(msg);}}
#define HR(x) checkHR((x),__LINE__)
struct Bytes{
  const BYTE* p;DWORD n;
  Bytes(int id){
    HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!r)throw runtime_error("Missing embedded data");
    n=SizeofResource(nullptr,r);p=(BYTE*)LockResource(LoadResource(nullptr,r));
    if(!p||n<8)throw runtime_error("Invalid embedded resource");
  }
};
struct Pose{
    float time=0,yaw=0,pitch=.021f,scale=.325f;
    float work=0,blink=0,wave=0,hop=0;
    float gazeX=0,gazeY=0,tail=0,tilt=0;
    float breath=0,lean=0,tap=0,swipe=0;
    float middle=0,tip=0,trail=0,fringe=0;
    float upright=0,spread=0,keying=0,stroke=0;
    float lockOn=0,confirm=0,keyR=0,keyL=0;
    float panelX=-.72f,panelY=2.36f,panelW=1,panelH=1;
    float panelPitch=.45f,panelYaw=-.14f,panelRoll=-.08f,traces=0;
    float forward=0,twist=0,turnHead=0,nod=0;
    float thighR=0,shinR=0,footR=0,tuckR=0;
    float thighL=0,shinL=0,footL=0,tuckL=0;
    float pelvis=0,run=0,heading=0,hang=0;
    float stride=0,wind=0,kick=0,swing=0;
    float bend=0,air=0,land=0,cheer=0;
    float call=0,sit=0,shock=0,smile=0;
    float dust=0,sparkle=0,prompt=0,dizzy=0;
    float indexAngle=0,reach=0,checkPose=0,unfold=0;
};
static_assert(sizeof(Pose)==18*16);
struct Surface{
    int size=0;
    HDC dc=nullptr;HBITMAP bmp=nullptr;HGDIOBJ prev=nullptr;
    BYTE* pixels=nullptr;
    void release(){
        if(dc&&prev)SelectObject(dc,prev);
        if(bmp)DeleteObject(bmp);
        if(dc)DeleteDC(dc);
        dc=nullptr;bmp=nullptr;prev=nullptr;pixels=nullptr;size=0;
    }
    ~Surface(){release();}
    void reset(int s){
        release();size=s;
        BITMAPINFO bi{};auto& h=bi.bmiHeader;h.biSize=sizeof(h);h.biWidth=s;h.biHeight=-s;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        if(!dc||!bmp)throw runtime_error("No DIB");
        prev=SelectObject(dc,bmp);
    }
    void present(HWND win,int x,int y){
        POINT dst{x,y},src{};SIZE sz{size,size};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(win,nullptr,&dst,&sz,dc,&src,0,&blend,ULW_ALPHA))
            throw runtime_error("Cannot update layered window");
    }
    HICON icon(){
        // The notification icon is generated from the rendered head.
        Surface tiny;tiny.reset(32);
        for(int y=0;y<32;++y)for(int x=0;x<32;++x){
            int sx=(int)(size*(.286+.463*(x+.5)/32.)),sy=(int)(size*(.026+.463*(y+.5)/32.));
            memcpy(tiny.pixels+4*(y*32+x),pixels+4*(sy*size+sx),4);
        }
        BYTE buf[128]{}; HBITMAP mask=CreateBitmap(32,32,1,1,buf);
        ICONINFO ii{};ii.fIcon=TRUE;ii.hbmColor=tiny.bmp;ii.hbmMask=mask;
        HICON ico=CreateIconIndirect(&ii);DeleteObject(mask);return ico;
    }
    void diagnosticPNG(IWICImagingFactory* fac,const wchar_t* path){
        ComPtr<IWICStream> stream;HR(fac->CreateStream(&stream));HR(stream->InitializeFromFilename(path,GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> enc; HR(fac->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc));HR(enc->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> f;HR(enc->CreateNewFrame(&f,nullptr));HR(f->Initialize(nullptr));HR(f->SetSize(size,size));
        auto pix=GUID_WICPixelFormat32bppBGRA;HR(f->SetPixelFormat(&pix));
        vector<BYTE> data(pixels,pixels+size*size*4);
        for(size_t j=0;j<data.size();j+=4)if(data[j+3])for(int k=0;k<3;k++)data[j+k]=(BYTE)min(255,data[j+k]*255/data[j+3]);
        HR(f->WritePixels(size,size*4,UINT(data.size()),data.data()));HR(f->Commit());HR(enc->Commit());
    }
};
struct Renderer{
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<ID3D11Buffer> uniforms;
    ComPtr<ID3D11Texture2D> color,flat,staging;
    ComPtr<ID3D11RenderTargetView> target;ComPtr<ID3D11DepthStencilView> depth;
    Surface screen;
    wstring adapter;UINT count[5]{},offset[5]{},samples=1;
    UINT draws=0,frames=0;
    static constexpr auto fmt=DXGI_FORMAT_B8G8R8A8_UNORM;
    Renderer(){
        HR(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        ComPtr<IDXGIFactory1> factory;HR(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> best;DXGI_ADAPTER_DESC1 which{};int bestScore=-1;
        for(UINT i=0;;++i){
            ComPtr<IDXGIAdapter1>a;if(FAILED(factory->EnumAdapters1(i,&a)))break;
            DXGI_ADAPTER_DESC1 v{};a->GetDesc1(&v);
            if(v.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)continue;
            int score=v.VendorId==0x8086?10:(v.DedicatedVideoMemory<512*1024*1024?3:1);
            if(score>bestScore){bestScore=score;best=a;which=v;}
        }
        if(!best)throw runtime_error("No graphics adapter");
        adapter=which.Description;
        D3D_FEATURE_LEVEL lvl=D3D_FEATURE_LEVEL_11_0;
        HR(D3D11CreateDevice(best.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT|D3D11_CREATE_DEVICE_SINGLETHREADED,&lvl,1,D3D11_SDK_VERSION,&device,nullptr,&ctx));
        UINT q=0,qd=0;
        device->CheckMultisampleQualityLevels(fmt,4,&q);
        device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT,4,&qd);
        if(q&&qd)samples=4;
        setup();assets();
    }
    void setup(){
        Bytes vs(102),ps(103);
        ComPtr<ID3D11VertexShader> vert;ComPtr<ID3D11PixelShader> pix;
        HR(device->CreateVertexShader(vs.p,vs.n,nullptr,&vert));HR(device->CreatePixelShader(ps.p,ps.n,nullptr,&pix));
        ctx->VSSetShader(vert.Get(),nullptr,0);ctx->PSSetShader(pix.Get(),nullptr,0);
        D3D11_INPUT_ELEMENT_DESC desc[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0},{"NORMAL",0,DXGI_FORMAT_R8G8B8A8_SNORM,0,12},
            {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,16},{"TEXCOORD",0,DXGI_FORMAT_R16G16_UNORM,0,20},
            {"TEXCOORD",1,DXGI_FORMAT_R8G8B8A8_UINT,0,24}};
        ComPtr<ID3D11InputLayout> layout;HR(device->CreateInputLayout(desc,5,vs.p,vs.n,&layout));
        ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        D3D11_BUFFER_DESC cbd{sizeof(Pose),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER};
        HR(device->CreateBuffer(&cbd,nullptr,&uniforms));
        ctx->VSSetConstantBuffers(0,1,uniforms.GetAddressOf());ctx->PSSetConstantBuffers(0,1,uniforms.GetAddressOf());
        D3D11_RASTERIZER_DESC raster{};raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;
        raster.DepthClipEnable=TRUE;raster.MultisampleEnable=TRUE;
        ComPtr<ID3D11RasterizerState> rs;HR(device->CreateRasterizerState(&raster,&rs));ctx->RSSetState(rs.Get());
        D3D11_BLEND_DESC blend{};blend.RenderTarget[0]={TRUE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,15};
        ComPtr<ID3D11BlendState> bs; HR(device->CreateBlendState(&blend,&bs));ctx->OMSetBlendState(bs.Get(),nullptr,~0u);
        D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.ComparisonFunc=D3D11_COMPARISON_NEVER;sd.MaxLOD=10;
        ComPtr<ID3D11SamplerState> ss;HR(device->CreateSamplerState(&sd,&ss));ctx->PSSetSamplers(0,1,ss.GetAddressOf());
    }
    void face(BYTE* p,UINT len){
        ComPtr<IWICStream> s;HR(wic->CreateStream(&s));HR(s->InitializeFromMemory(p,len));
        ComPtr<IWICBitmapDecoder> dec;HR(wic->CreateDecoderFromStream(s.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&dec));
        ComPtr<IWICBitmapFrameDecode> f;HR(dec->GetFrame(0,&f));
        constexpr UINT w=768,h=512;
        ComPtr<IWICBitmapScaler> scaler;HR(wic->CreateBitmapScaler(&scaler));HR(scaler->Initialize(f.Get(),w,h,WICBitmapInterpolationModeFant));
        ComPtr<IWICFormatConverter> conv;HR(wic->CreateFormatConverter(&conv));HR(conv->Initialize(scaler.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        vector<BYTE> rgba(w*h*4);HR(conv->CopyPixels(nullptr,w*4,(UINT)rgba.size(),rgba.data()));
        D3D11_TEXTURE2D_DESC tex{w,h,0,1,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};
        ComPtr<ID3D11Texture2D> t;HR(device->CreateTexture2D(&tex,nullptr,&t));
        ctx->UpdateSubresource(t.Get(),0,nullptr,rgba.data(),w*4,0);
        ComPtr<ID3D11ShaderResourceView> view;HR(device->CreateShaderResourceView(t.Get(),nullptr,&view));ctx->GenerateMips(view.Get());ctx->PSSetShaderResources(0,1,view.GetAddressOf());
    }
    void assets(){
        Bytes pack(101);ULONG len=pack.n;
        if(len>4000000||len<32)throw runtime_error("Unexpected asset length");
        UINT h[8];memcpy(h,pack.p,32);UINT png=h[0],nv=h[1],ni=h[2],n=0;
        if(32ull+png+nv*28ull+ni*2ull!=len||nv>65535)throw runtime_error("Bad mesh");
        for(int i=0;i<5;++i){offset[i]=n;count[i]=h[i+3];n+=count[i];}
        if(n!=ni)throw runtime_error("Bad indices");
        auto buf=[&](const BYTE* data,UINT size,UINT flags){
            D3D11_BUFFER_DESC bd{size,D3D11_USAGE_IMMUTABLE,flags};D3D11_SUBRESOURCE_DATA init{data};
            ComPtr<ID3D11Buffer>b;HR(device->CreateBuffer(&bd,&init,&b));return b;
        };
        auto ptr=const_cast<BYTE*>(pack.p)+32;
        face(ptr,png);
        auto v=buf(ptr+png,nv*28,D3D11_BIND_VERTEX_BUFFER);
        auto ix=buf(ptr+png+nv*28,ni*2,D3D11_BIND_INDEX_BUFFER);
        UINT stride=28,start=0;ctx->IASetVertexBuffers(0,1,v.GetAddressOf(),&stride,&start);
        ctx->IASetIndexBuffer(ix.Get(),DXGI_FORMAT_R16_UINT,0);
    }
    void resize(int side){
        if(screen.size==side&&target)return;
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        target.Reset();depth.Reset();staging.Reset();color.Reset();flat.Reset();
        screen.reset(side);
        UINT n=side;D3D11_TEXTURE2D_DESC tex{n,n,1,1,fmt,{samples,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET};
        HR(device->CreateTexture2D(&tex,nullptr,&color));HR(device->CreateRenderTargetView(color.Get(),nullptr,&target));
        tex.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;tex.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> z;HR(device->CreateTexture2D(&tex,nullptr,&z));HR(device->CreateDepthStencilView(z.Get(),nullptr,&depth));
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());
        D3D11_VIEWPORT vp{0,0,float(n),float(n),0,1};ctx->RSSetViewports(1,&vp);
        tex.Format=fmt;tex.SampleDesc.Count=1;tex.BindFlags=0;
        if(samples>1)HR(device->CreateTexture2D(&tex,nullptr,&flat));else flat=color;
        tex.Usage=D3D11_USAGE_STAGING;tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        HR(device->CreateTexture2D(&tex,nullptr,&staging));
    }
    void render(const Pose& p,int side){
        resize(side);
        const float blank[4]{};
        ctx->ClearRenderTargetView(target.Get(),blank);ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->UpdateSubresource(uniforms.Get(),0,nullptr,&p,0,0);
        auto issue=[&](int i){ctx->DrawIndexed(count[i],offset[i],0);draws++;};
        issue(0);issue(p.work<.5f?1:2);
        if(p.work>.025f)issue(3);
        if(p.dust+p.sparkle+p.prompt+p.dizzy>.001f)issue(4);
        if(samples>1)ctx->ResolveSubresource(flat.Get(),0,color.Get(),0,fmt);
        ctx->CopyResource(staging.Get(),flat.Get());
        D3D11_MAPPED_SUBRESOURCE mem{};HR(ctx->Map(staging.Get(),0,D3D11_MAP_READ,0,&mem));
        for(int y=0;y<side;++y)memcpy(screen.pixels+y*side*4,(BYTE*)mem.pData+mem.RowPitch*y,side*4);
        ctx->Unmap(staging.Get(),0);frames++;
    }
};
