struct IN
{
    float3 Position : POSITION;
    float2 Texcoord : TEXCOORD0;
    
    uint InstanceID : SV_InstanceID;
};

struct OUT
{
    float4 Position : SV_POSITION;
    float2 Texcoord : TEXCOORD0;
    
    uint ViewportIndex : SV_ViewportArrayIndex;
};

cbuffer PerFrame : register(b0)
{
    matrix ViewProj[2]; // 左右分
};
cbuffer PerObject : register(b1)
{
    matrix World;
};

Texture2D DisplacementMap : register(t0, space0);
SamplerState Sampler : register(s0, space0);

OUT main(IN In)
{
    OUT Out;
    
    Out.ViewportIndex = In.InstanceID % 2;
    
    const float HeightScale = 0.2f;
    const float Height = HeightScale * DisplacementMap.SampleLevel(Sampler, Out.Texcoord, 0).r;
    
    const float4 Pos = float4(In.Position.xy, In.Position.z + Height, 1.0f);
    Out.Position = mul(ViewProj[Out.ViewportIndex], mul(World, Pos));
    Out.Texcoord = In.Texcoord;
    
    return Out;
}