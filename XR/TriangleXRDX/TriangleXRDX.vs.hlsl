struct IN
{
    float3 Position : POSITION;
    //float3 Normal : NORMAL;
    //float2 Texcoord : TEXCOORD0;
    //float4 Color : COLOR0;
    
    uint InstanceID : SV_InstanceID;
};

struct OUT
{
    float4 Position : SV_POSITION;
    //float3 Normal : NORMAL;
    //float2 Texcoord : TEXCOORD0;
    //float4 Color : COLOR0;
    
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

OUT main(IN In)
{
    OUT Out;
    
    Out.ViewportIndex = In.InstanceID % 2;
    
    //Out.Position = mul(mul(float4(In.Position, 1.0f), World), ViewProj[Out.ViewportIndex]);
    Out.Position = mul(ViewProj[Out.ViewportIndex], mul(World, float4(In.Position, 1.0f)));
    
    return Out;
}