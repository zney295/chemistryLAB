// Standalone Win64 D3D11 pixel shader probe. Run from the directory of Probe.hlsl.
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <vector>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"d3dcompiler.lib")
using Microsoft::WRL::ComPtr;
void check(HRESULT hr){ if(FAILED(hr)){fprintf(stderr,"HRESULT %08lx\n",hr);exit(1);} }
ComPtr<ID3DBlob> shader(int mode,bool vs=false){
    char id[]={char('0'+mode),0};
    D3D_SHADER_MACRO defs[]={{"MODE",id},{nullptr,nullptr}};
    ComPtr<ID3DBlob> code,err;
    HRESULT hr=D3DCompileFromFile(L"Probe.hlsl",defs,D3D_COMPILE_STANDARD_FILE_INCLUDE,
        mode==6?(vs?"quadVS":"quadPS"):(vs?"vs":"ps"),vs?"vs_5_0":"ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&err);
    if(err) fprintf(stderr,"%s",(char*)err->GetBufferPointer());
    check(hr);return code;
}
int main(){
    ComPtr<IDXGIFactory1> factory;
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> gpu;
    for(UINT i=0;;i++){
        check(factory->EnumAdapters1(i,gpu.ReleaseAndGetAddressOf()));
        DXGI_ADAPTER_DESC1 desc{};check(gpu->GetDesc1(&desc));
        if(desc.VendorId==0x10de){printf("%ls\n",desc.Description);break;}
    }
    ComPtr<ID3D11Device> dev; ComPtr<ID3D11DeviceContext> ctx;
    check(D3D11CreateDevice(gpu.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&dev,nullptr,&ctx));
    D3D11_TEXTURE2D_DESC td{1632,918,1,1,DXGI_FORMAT_R16G16B16A16_FLOAT,{1,0},
        D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET,0,0};
    ComPtr<ID3D11Texture2D> tex;
    check(dev->CreateTexture2D(&td,nullptr,&tex));
    ComPtr<ID3D11RenderTargetView> rt;
    check(dev->CreateRenderTargetView(tex.Get(),nullptr,&rt));
    D3D11_VIEWPORT vp{0,0,1632,918,0,1};
    ctx->RSSetViewports(1,&vp);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    auto code=shader(0,true);
    ComPtr<ID3D11VertexShader> vs;
    check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&vs));
    ctx->VSSetShader(vs.Get(),nullptr,0);
    float params[]={0,10,4,2, 8,6,20,0, 0.5f,0.15f,0.01f,0.1f, 0.01f,0.3f,0.7f,1,
        1,1,1,0.3f, 0.99f,0.8f,0.4f,0, 0.3f,1.47f,1.5f,0.8f};
    D3D11_BUFFER_DESC bd{sizeof(params),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
    D3D11_SUBRESOURCE_DATA data{params,0,0};
    ComPtr<ID3D11Buffer> cb;check(dev->CreateBuffer(&bd,&data,&cb));
    ctx->PSSetConstantBuffers(0,1,cb.GetAddressOf());
    auto qc=shader(6,true);
    ComPtr<ID3D11VertexShader> quad;
    check(dev->CreateVertexShader(qc->GetBufferPointer(),qc->GetBufferSize(),nullptr,&quad));
    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0]={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,
        D3D11_BLEND_ZERO,D3D11_BLEND_ONE,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
    ComPtr<ID3D11BlendState> add;
    check(dev->CreateBlendState(&blend,&add));
    ComPtr<ID3D11PixelShader> ps[7];
    for(int i=0;i<7;i++){
        auto c=shader(i);
        check(dev->CreatePixelShader(c->GetBufferPointer(),c->GetBufferSize(),nullptr,&ps[i]));
    }
    td.Width=14;td.Height=1;td.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
    ComPtr<ID3D11Texture2D> testTarget,stage;
    ComPtr<ID3D11RenderTargetView> target;
    check(dev->CreateTexture2D(&td,nullptr,&testTarget));
    check(dev->CreateRenderTargetView(testTarget.Get(),nullptr,&target));
    td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(dev->CreateTexture2D(&td,nullptr,&stage));
    ctx->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
    ctx->PSSetShader(ps[5].Get(),nullptr,0);ctx->Draw(3,0);
    ctx->CopyResource(stage.Get(),testTarget.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    check(ctx->Map(stage.Get(),0,D3D11_MAP_READ,0,&map));
    double expected[][4]={{6,0,0,1},{0,0,0,1},{6,2,0,1},{6,2,0,1},{2,0,0,1},{0,0,0,1},
        {8,0,0,1},{6*sqrt(1.04),2*sqrt(1.04),0,1},{5,0,0,1},{2,3,0,1},
        {exp(-2.),exp(-3.),1,0},{1,1,1,0},{0,0,0,1},{-sqrt(.5),0,sqrt(.5),1}};
    for(int i=0;i<14;i++)for(int j=0;j<4;j++){
        float got=((float*)map.pData)[4*i+j];
        if(!(fabs(got-expected[i][j])<0.0002)){
            printf("FAIL case %d channel %d got %.7f expected %.7f\n",i,j,got,expected[i][j]);return 2;
        }
    }
    ctx->Unmap(stage.Get(),0);
    printf("14 GPU readback cases passed. D3D11 1632x918 RGBA16F, no depth, blend only on instanced batch.\n");
    ctx->OMSetRenderTargets(1,rt.GetAddressOf(),nullptr);
    auto query=[&](D3D11_QUERY t){
        ComPtr<ID3D11Query> q; D3D11_QUERY_DESC desc{t,0};
        check(dev->CreateQuery(&desc,&q));return q;
    };
    auto dis=query(D3D11_QUERY_TIMESTAMP_DISJOINT);
    auto start=query(D3D11_QUERY_TIMESTAMP),end=query(D3D11_QUERY_TIMESTAMP);
    auto read=[&](auto& q,auto& v){
        HRESULT hr;
        while((hr=ctx->GetData(q.Get(),&v,sizeof(v),0))==S_FALSE) Sleep(0);
        check(hr);
    };
    auto count=query(D3D11_QUERY_OCCLUSION);
    std::vector<double> samples[6];
    for(int pass=-12;pass<61;pass++)for(int k=0;k<6;k++){
        int i=(pass+12+k)%6;
        bool batch=i==5;
        ctx->IASetPrimitiveTopology(batch?D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP:D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->OMSetBlendState(batch?add.Get():nullptr,nullptr,0xffffffff);
        ctx->VSSetShader(batch?quad.Get():vs.Get(),nullptr,0);
        ctx->PSSetShader(ps[batch?6:i].Get(),nullptr,0);
        if(pass==-12 && (i==0 || batch)){
            ctx->Begin(count.Get());
            if(batch)ctx->DrawInstanced(4,20,0,0);else ctx->Draw(3,0);
            ctx->End(count.Get());
            UINT64 covered=0;read(count,covered);
            printf("Coverage mode %d: %llu samples\n",i,covered);
            if(covered!=(batch?20*128*128:1632*918))return 4;
        }
        ctx->Begin(dis.Get());ctx->End(start.Get());
        for(int j=0;j<16;j++){
            if(batch)ctx->DrawInstanced(4,20,0,0);else ctx->Draw(3,0);
        }
        ctx->End(end.Get());ctx->End(dis.Get());
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT freq{};UINT64 t0,t1;
        read(dis,freq);read(start,t0);read(end,t1);
        if(!freq.Disjoint && pass>=0) samples[i].push_back(1000.*(t1-t0)/freq.Frequency/16.);
    }
    const char* names[]={"UV","Glass","Path+Liquid","Caustic","Meniscus","20x128 additive instanced"};
    for(int i=0;i<6;i++){
        auto& s=samples[i];if(s.empty())return 3;
        std::sort(s.begin(),s.end());
        printf("%s n=%zu median %.5f ms p95 %.5f ms per draw\n",names[i],s.size(),s[s.size()/2],s[size_t(ceil(.95*s.size()))-1]);
    }
}
