#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: GPU model animation. A model's frames (and, for MD5/IQM models,
// its skinning weights) sit on the GPU once (vk_gpumodel.c); each vertex
// reads its own from them, so the CPU no longer lerps or skins every vertex
// each frame (R_LerpVerts) or builds the vertex list. Matches the CPU path:
// frames lerped as R_StaticVerts does, skinned with every weight as
// R_SkeletalVerts_Worker does, the same powerup shell push and the same light
// (dot(normal, shadevector) + 1, the current frame's normal).
layout(location = 0) in vec2 inTexCoord;
layout(location = 1) in uint inIndex; // the model's vertex (xyz index)

layout(push_constant) uniform PushConstant
{
    mat4 vpMatrix;
} pc;

layout(set = 1, binding = 0) uniform UniformBufferObject
{
    // model.frag reads this first part
    mat4 model;
    int textured;
    vec4 fx;
    vec4 fxColor;
    vec4 viewOrigin;
    vec4 fxShape;     // optech2: a mod's effect tuning (effects.txt)
    // the animation and light
    vec4 move;        // xyz: added before the entity's scale (lerp move, frame translates)
    vec4 frontv;      // xyz: the current frame's scale times its share
    vec4 backv;       // xyz: the old frame's scale times its share
    vec4 entScale;    // xyz: the entity's scale
    vec4 shadelight;  // rgb: the light; a: alpha
    vec4 shadevector; // xyz: the light's way; w: 1 for a flat colour (shells)
    vec4 shell;       // x: push along the normal, y: grow from the center, z: 1 for a shell
    vec4 shellCenter; // xyz
    ivec4 anim;       // x: the frame's first word, y: the old frame's, z: 1 when skinned, w: joints
    ivec4 skin;       // x: the vertices' first word (weight start, count), y: the weights'
} ubo;

// frames: per frame and vertex 3 words (x|y<<16, z|n0<<16|n1<<24, n2);
// then per vertex 2 words (first weight, count); then per weight 5 words
// (joint, bias, x, y, z)
layout(std430, set = 2, binding = 0) readonly buffer ModelData
{
    uint words[];
} md;

// per joint three rows: rotation row in xyz, position in w (R_SkeletalBones)
layout(set = 3, binding = 0) uniform Bones
{
    vec4 rows[255];
} bones;

layout(location = 0) out vec4 color;
layout(location = 1) out vec2 texCoord;
layout(location = 2) out int textured;
layout(location = 3) out vec3 worldPos;

out gl_PerVertex {
    vec4 gl_Position;
};

vec3 FramePosition(int frameBase)
{
    uint at = uint(frameBase) + inIndex * 3u;
    uint a = md.words[at], b = md.words[at + 1u];

    return vec3(float(a & 0xffffu), float(a >> 16), float(b & 0xffffu));
}

// signed bytes / 127, as r_byteNormalScale
vec3 FrameNormal(int frameBase)
{
    uint at = uint(frameBase) + inIndex * 3u;
    int b = int(md.words[at + 1u]), c = int(md.words[at + 2u]);

    return vec3(float((b << 8) >> 24), float(b >> 24), float((c << 24) >> 24)) / 127.0;
}

vec3 Skinned()
{
    uint at = uint(ubo.skin.x) + inIndex * 2u;
    uint start = md.words[at], count = md.words[at + 1u];
    vec3 result = vec3(0.0);

    for (uint k = 0u; k < count; k++)
    {
        uint w = uint(ubo.skin.y) + (start + k) * 5u;
        uint joint = md.words[w];

        if (joint >= uint(ubo.anim.w))
        {
            break;
        }

        float bias = uintBitsToFloat(md.words[w + 1u]);
        vec3 p = vec3(uintBitsToFloat(md.words[w + 2u]), uintBitsToFloat(md.words[w + 3u]),
            uintBitsToFloat(md.words[w + 4u]));
        uint r = joint * 3u;

        result += bias * vec3(dot(bones.rows[r].xyz, p) + bones.rows[r].w,
            dot(bones.rows[r + 1u].xyz, p) + bones.rows[r + 1u].w,
            dot(bones.rows[r + 2u].xyz, p) + bones.rows[r + 2u].w);
    }

    return result;
}

void main()
{
    vec3 normal = FrameNormal(ubo.anim.x);
    vec3 position;

    if (ubo.anim.z != 0)
    {
        position = ubo.entScale.xyz * (Skinned() + ubo.move.xyz);
    }
    else
    {
        position = ubo.entScale.xyz * (ubo.move.xyz + FramePosition(ubo.anim.y) * ubo.backv.xyz +
            FramePosition(ubo.anim.x) * ubo.frontv.xyz);
    }

    if (ubo.shell.z > 0.5)
    {
        position = ubo.shellCenter.xyz + (position - ubo.shellCenter.xyz) * ubo.shell.y + normal * ubo.shell.x;
    }

    vec4 world = ubo.model * vec4(position, 1.0);
    gl_Position = pc.vpMatrix * world;
    worldPos = world.xyz;

    float l = (ubo.shadevector.w > 0.5) ? 1.0 : dot(normal, ubo.shadevector.xyz) + 1.0;
    color = vec4(l * ubo.shadelight.rgb, ubo.shadelight.a);
    texCoord = inTexCoord;
    textured = ubo.textured;
}
