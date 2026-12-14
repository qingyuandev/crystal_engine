cbuffer ModelConstants : register(b0)
{
    row_major float4x4 modelViewProjection;
};

struct VertexOutput
{
    float4 position : SV_Position;
    float4 color : COLOR;
};

VertexOutput main(float3 position : POSITION, float4 color : COLOR)
{
    VertexOutput output;
    output.position = mul(float4(position, 1.0), modelViewProjection);
    output.color = color;
    return output;
}
