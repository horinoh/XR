struct IN
{
    uint InstanceID : INSTANCE_ID;
};

struct OUT
{
    float4 Position : SV_POSITION;
    //float3 Normal : NORMAL;
    //float3 Tangent : TANGENT;
    float2 Texcoord : TEXCOORD0;
    
    uint ViewportIndex : SV_ViewportArrayIndex;
};

struct TESS_FACTOR
{
    float Edge[4] : SV_TessFactor;
    float Inside[2] : SV_InsideTessFactor;
};

cbuffer PerFrame : register(b0)
{
    matrix ViewProj[2]; // 左右分
};
cbuffer PerObject : register(b1)
{
    matrix World;
};

//Texture2D DisplacementMap : register(t0, space0);
//SamplerState Sampler : register(s0, space0);

[domain("quad")]
OUT main(const TESS_FACTOR tess, const float2 uv : SV_DomainLocation, const OutputPatch<IN, 4> quad)
{
    OUT Out;

    Out.ViewportIndex = quad[0].InstanceID % 2;    

    //const float HeightScale = 0.2f;
    //float4 Pos = float4(2.0f * uv - 1.0f, HeightScale * DisplacementMap.SampleLevel(Sampler, Out.Texcoord, 0).r, 1.0f);
    //float4 Pos = float4(2.0f * uv - 1.0f, 0.0f, 1.0f);
    const float pi = acos(-1.0f);
    float4 Pos = float4(2.0f * uv - 1.0f, sin((2 * uv.x - 1) * pi * 5) * 0.05f, 1.0f);
    Out.Position = mul(ViewProj[Out.ViewportIndex], mul(World, Pos));
    
    //Out.Normal = float3(0.0f, 1.0f, 0.0f);
    //Out.Tangent = float3(1.0f, 0.0f, 0.0f);

    Out.Texcoord = float2(uv.x, 1.0f - uv.y);
    
    return Out;
}
