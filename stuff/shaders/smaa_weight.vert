#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : require

// optech2: SMAA weight pass, vertex side: a full screen triangle and SMAA's lookup offsets

layout(push_constant) uniform PushConstant
{
	vec4 rtMetrics;
} pc;

#define SMAA_RT_METRICS pc.rtMetrics
#define SMAA_INCLUDE_PS 0
#include "smaa_common.h"
#include "SMAA.hlsl"

out gl_PerVertex {
	vec4 gl_Position;
};

layout(location = 0) out vec2 texcoord;
layout(location = 1) out vec4 offset0;
layout(location = 2) out vec4 offset1;
layout(location = 3) out vec4 offset2;
layout(location = 4) out vec2 pixcoord;

void main()
{
	vec4 offsets[3];
	texcoord = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	gl_Position = vec4(texcoord * 2.0 - 1.0, 0.0, 1.0);
	SMAABlendingWeightCalculationVS(texcoord, pixcoord, offsets);
	offset0 = offsets[0]; offset1 = offsets[1]; offset2 = offsets[2];
}
