Texture2D<float4> InputTexture : register(t0);
SamplerState Sampler : register(s0);

RWStructuredBuffer<float> OutputTensor : register(u0);

cbuffer PreprocessParams : register(b0)
{
    uint Width;
    uint Height;
    uint Padding0;
    uint Padding1;
};

//static const uint Width = 364;
//static const uint Height = 728;

// 正規化パラメータ
static const float3 Mean = float3(0.485f, 0.456f, 0.406f);
static const float3 Std = float3(0.229f, 0.224f, 0.225f);

[numthreads(8, 8, 1)]
void main(uint3 DispatchThreadID : SV_DispatchThreadID)
{    
    if (DispatchThreadID.x >= Width || DispatchThreadID.y >= Height) {
        return;
    }

 #if false
    // ピクセル中心の UV 座標でバイリニアサンプリング
    const float2 UV = (float2(DispatchThreadID.xy) + 0.5f) / float2(Width, Height);
    const float3 RGB = InputTexture.SampleLevel(Sampler, UV, 0).rgb;

    // 正規化
    const float3 Norm = (RGB - Mean) / Std;

    // NCHW インデックス計算 (N=1, C=3, H=Height, W=Width)
    uint PlaneSize = Width * Height;
    uint PixelIdx = DispatchThreadID.y * Width + DispatchThreadID.x;

    OutputTensor[0 * PlaneSize + PixelIdx] = Norm.r;
    OutputTensor[1 * PlaneSize + PixelIdx] = Norm.g;
    OutputTensor[2 * PlaneSize + PixelIdx] = Norm.b;
#endif
}
