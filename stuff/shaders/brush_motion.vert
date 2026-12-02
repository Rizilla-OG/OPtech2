#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: motion vectors for a moving brush model (a door, a lift, a
// rotating fan; vk_motion.c, M3.5): its vertex placed with this frame's and
// the frame before's model matrix. model_motion.frag writes the difference.
layout(location = 0) in vec3 inVertex;

// the same block as model_motion.vert (only the matrices and params are used)
layout(set = 0, binding = 0) uniform MotionModel
{
    mat4 model;
    mat4 prevModel;
    mat4 viewProj;
    mat4 prevViewProj;
    vec4 move;
    vec4 frontv;
    vec4 backv;
    vec4 entScale;
    vec4 prevMove;
    vec4 prevFrontv;
    vec4 prevBackv;
    vec4 prevEntScale;
    ivec4 anim;
    ivec4 prevAnim;
    ivec4 skin;
    vec4 params;
    vec4 jitter;       // TAA\'s camera shift in NDC: xy this frame\'s, zw the frame before\'s
} ubo;

layout(location = 0) out vec4 currentClip;
layout(location = 1) out vec4 previousClip;

out gl_PerVertex {
    vec4 gl_Position;
};

void main()
{
    currentClip = ubo.viewProj * (ubo.model * vec4(inVertex, 1.0));
    previousClip = ubo.prevViewProj * (ubo.prevModel * vec4(inVertex, 1.0));
    gl_Position = currentClip;
}
