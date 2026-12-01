#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : require

// optech2: SMAA blend pass, vertex side: a full screen triangle and SMAA's lookup offsets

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

void main()
{
	
	texcoord = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	gl_Position = vec4(texcoord * 2.0 - 1.0, 0.0, 1.0);
	SMAANeighborhoodBlendingVS(texcoord, offset0);
	
}
