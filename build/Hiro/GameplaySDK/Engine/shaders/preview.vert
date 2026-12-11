#version 450

layout(location = 0) in vec2 vertexPosition;
layout(location = 1) in vec3 vertexColor;
layout(location = 0) out vec3 color;

layout(push_constant) uniform DrawProperties {
    vec2 position;
    float scale;
    float rotation;
    vec3 tint;
    float verticalAspect;
} mesh;

void main()
{
    float s = sin(mesh.rotation);
    float c = cos(mesh.rotation);
    vec2 p = mat2(c, s, -s, c) * (vertexPosition * vec2(1.0, mesh.verticalAspect)) * mesh.scale + mesh.position;
    // Hiro's scene coordinates are Y-up, while Vulkan's viewport maps positive Y down.
    gl_Position = vec4(p.x, -p.y, 0.0, 1.0);
    color = vertexColor * mesh.tint;
}
