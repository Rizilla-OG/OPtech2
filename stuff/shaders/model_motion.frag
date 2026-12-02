#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: a model's motion vector (model_motion.vert): (previous - current)
// in texture coordinates, or a colour for r_motionvectors 2.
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

layout(location = 0) in vec4 currentClip;
layout(location = 1) in vec4 previousClip;

layout(location = 0) out vec4 outMotion;

void main()
{
    // both positions without TAA's camera shift (each frame's own)
    vec2 motion = ((previousClip.xy / previousClip.w - ubo.jitter.zw) - (currentClip.xy / currentClip.w - ubo.jitter.xy)) * 0.5;

    if (ubo.params.x > 0.5)
    {
        outMotion = vec4(clamp(0.5 + motion * ubo.params.y, 0.0, 1.0), 0.5, 1.0);
    }
    else
    {
        outMotion = vec4(motion, 0.0, 0.0);
    }
}
