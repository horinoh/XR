struct IN
{
    float4 Position : SV_POSITION;
    //float3 Normal : NORMAL;
    //float2 Texcoord : TEXCOORD0;
    //float4 Color : COLOR0;
};

float4 main(IN In) : SV_TARGET
{
    return float4(0.0f, 1.0f, 0.0f, 1.0f);
}