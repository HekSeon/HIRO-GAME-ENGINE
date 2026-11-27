cbuffer SceneTransform : register(b0)
{
    float2 MeshPosition;
    float MeshScale;
};

struct VertexOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
};

VertexOutput Main(float2 position : POSITION, float3 color : COLOR)
{
    VertexOutput output;
    output.position = float4(position * MeshScale + MeshPosition, 0.0, 1.0);
    output.color = color;
    return output;
}
