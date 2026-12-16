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

OUT main(IN In)
{
    OUT Out;
    
    Out.ViewportIndex = In.InstanceID % 2;
    
    const float4 Pos = float4(In.Position, 1.0f);
    Out.Position = mul(ViewProj[Out.ViewportIndex], mul(World, Pos));
    Out.Texcoord = In.Texcoord;
    
    return Out;
}