cbuffer SceneTransform : register(b0)
{
    float2 MeshPosition;
    float MeshScale;
    float MeshRotation;
    float3 MeshTint;
    float VerticalAspect;
};

struct VertexOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
};

VertexOutput Main(float2 position : POSITION, float3 color : COLOR)
{
    VertexOutput output;
    float sine, cosine;
    sincos(MeshRotation, sine, cosine);
    position.y *= VerticalAspect;
    float2 rotated = float2(cosine * position.x - sine * position.y,
        sine * position.x + cosine * position.y);
    output.position = float4(rotated * MeshScale + MeshPosition, 0.0, 1.0);
    output.color = color * MeshTint;
    return output;
}
