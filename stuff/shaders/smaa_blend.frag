#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : require

layout(push_constant) uniform PushConstant
{
	layout(offset = 68) float invWidth;
	layout(offset = 72) float invHeight;
	layout(offset = 76) float width;
	layout(offset = 80) float height;
} pc;

#define SMAA_RT_METRICS vec4(pc.invWidth, pc.invHeight, pc.width, pc.height)
#define SMAA_INCLUDE_VS 0
#include "smaa_common.h"
#include "SMAA.hlsl"

// optech2: SMAA pass 3: each pixel blended with its neighbours by the weights
layout(set = 0, binding = 0) uniform sampler2D colorTex;
layout(set = 1, binding = 0) uniform sampler2D blendTex;

layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 offset0;

layout(location = 0) out vec4 fragmentColor;

void main()
{
	fragmentColor = SMAANeighborhoodBlendingPS(texcoord, offset0, colorTex, blendTex);
}
