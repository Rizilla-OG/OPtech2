#version 450
#extension GL_ARB_separate_shader_objects : enable

layout(location = 0) in vec3 inVertex;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec2 inTexCoord;

layout(push_constant) uniform PushConstant
{
    mat4 vpMatrix;
} pc;

layout(set = 1, binding = 0) uniform UniformBufferObject
{
    mat4 model;
    int textured;
    vec4 fx; // optech2: effect id, amount, time (model_fx.glsl)
    vec4 fxColor;
    vec4 viewOrigin;
    vec4 fxShape; // optech2: a mod's effect tuning (effects.txt)
} ubo;

layout(location = 0) out vec4 color;
layout(location = 1) out vec2 texCoord;
layout(location = 2) out int textured;
layout(location = 3) out vec3 worldPos; // optech2: for the effect shaders

out gl_PerVertex {
    vec4 gl_Position;
};

void main() {
    vec4 world = ubo.model * vec4(inVertex, 1.0);
    gl_Position = pc.vpMatrix * world;
    worldPos = world.xyz;
    color = inColor;
    texCoord = inTexCoord;
    textured = ubo.textured;
}
