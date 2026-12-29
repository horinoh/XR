StructuredBuffer<float> InputDepthTensor : register(t0);
RWTexture2D<float> OutputDepthTexture : register(u0);

cbuffer PostprocessParams : register(b0)
{
    uint Width; 
    uint Height;
    float MinVal;
    float MaxVal;
    uint InvertDepth;
    uint Normalize;
    uint Pad0;
    uint Pad1;
};

[numthreads(8, 8, 1)]
void main(uint3 DispatchThreadID : SV_DispatchThreadID)
{
    if (DispatchThreadID.x >= Width || DispatchThreadID.y >= Height) {
        return;
    }
    
    const uint PixelIdx = DispatchThreadID.y * Width + DispatchThreadID.x;
    const float RawDepth = InputDepthTensor[PixelIdx];

    // 0.0 〜 1.0 にクランプ正規化
    const float Normalized = saturate((RawDepth - 0.0f) * 1.0f);

    OutputDepthTexture[DispatchThreadID.xy] = Normalized;
}
