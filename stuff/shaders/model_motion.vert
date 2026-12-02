#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: motion vectors for a model (vk_motion.c, M3.5). The vertex is
// placed twice from the model's frames on the GPU (as model_gpu.vert does):
// where it is this frame, and where it was the frame before (that frame's
// pose, place and camera). model_motion.frag writes the difference.
layout(location = 0) in vec2 inTexCoord;
layout(location = 1) in uint inIndex; // the model's vertex (xyz index)

layout(set = 0, binding = 0) uniform MotionModel
{
    mat4 model;
    mat4 prevModel;
    mat4 viewProj;
    mat4 prevViewProj;
    vec4 move;         // as model_gpu.vert, this frame
    vec4 frontv;
    vec4 backv;
    vec4 entScale;
    vec4 prevMove;     // and the frame before
    vec4 prevFrontv;
    vec4 prevBackv;
    vec4 prevEntScale;
    ivec4 anim;        // x: the frame's first word, y: the old frame's, z: 1 when skinned, w: joints
    ivec4 prevAnim;
    ivec4 skin;        // x: the vertices' first word, y: the weights'
    vec4 params;       // x: 1 = show as colours, y: their scale
    vec4 jitter;       // TAA\'s camera shift in NDC: xy this frame\'s, zw the frame before\'s
} ubo;

layout(std430, set = 1, binding = 0) readonly buffer ModelData
{
    uint words[];
} md;

layout(set = 2, binding = 0) uniform Bones
{
    vec4 rows[255];
} bones;

layout(set = 3, binding = 0) uniform PrevBones
{
    vec4 rows[255];
} prevBones;

layout(location = 0) out vec4 currentClip;
layout(location = 1) out vec4 previousClip;

out gl_PerVertex {
    vec4 gl_Position;
};

vec3 FramePosition(int frameBase)
{
    uint at = uint(frameBase) + inIndex * 3u;
    uint a = md.words[at], b = md.words[at + 1u];

    return vec3(float(a & 0xffffu), float(a >> 16), float(b & 0xffffu));
}

// one weight's joint and position; the caller applies its joint's rows
uint WeightAt(uint k, out float bias, out vec3 p)
{
    uint w = uint(ubo.skin.y) + k * 5u;

    bias = uintBitsToFloat(md.words[w + 1u]);
    p = vec3(uintBitsToFloat(md.words[w + 2u]), uintBitsToFloat(md.words[w + 3u]), uintBitsToFloat(md.words[w + 4u]));
    return md.words[w];
}

vec3 Skinned(bool previous)
{
    uint at = uint(ubo.skin.x) + inIndex * 2u;
    uint start = md.words[at], count = md.words[at + 1u];
    uint joints = uint(previous ? ubo.prevAnim.w : ubo.anim.w);
    vec3 result = vec3(0.0);

    for (uint k = 0u; k < count; k++)
    {
        float bias;
        vec3 p;
        uint joint = WeightAt(start + k, bias, p);
        uint r = joint * 3u;

        if (joint >= joints)
        {
            break;
        }

        if (previous)
        {
            result += bias * vec3(dot(prevBones.rows[r].xyz, p) + prevBones.rows[r].w,
                dot(prevBones.rows[r + 1u].xyz, p) + prevBones.rows[r + 1u].w,
                dot(prevBones.rows[r + 2u].xyz, p) + prevBones.rows[r + 2u].w);
        }
        else
        {
            result += bias * vec3(dot(bones.rows[r].xyz, p) + bones.rows[r].w,
                dot(bones.rows[r + 1u].xyz, p) + bones.rows[r + 1u].w,
                dot(bones.rows[r + 2u].xyz, p) + bones.rows[r + 2u].w);
        }
    }

    return result;
}

void main()
{
    vec3 position, previous;

    if (ubo.anim.z != 0)
    {
        position = ubo.entScale.xyz * (Skinned(false) + ubo.move.xyz);
        previous = ubo.prevEntScale.xyz * (Skinned(true) + ubo.prevMove.xyz);
    }
    else
    {
        position = ubo.entScale.xyz * (ubo.move.xyz + FramePosition(ubo.anim.y) * ubo.backv.xyz +
            FramePosition(ubo.anim.x) * ubo.frontv.xyz);
        previous = ubo.prevEntScale.xyz * (ubo.prevMove.xyz + FramePosition(ubo.prevAnim.y) * ubo.prevBackv.xyz +
            FramePosition(ubo.prevAnim.x) * ubo.prevFrontv.xyz);
    }

    currentClip = ubo.viewProj * (ubo.model * vec4(position, 1.0));
    previousClip = ubo.prevViewProj * (ubo.prevModel * vec4(previous, 1.0));
    gl_Position = currentClip;
}
