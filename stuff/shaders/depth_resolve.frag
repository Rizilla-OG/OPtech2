#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: the world depth, one sample per pixel (vk_depthresolve.c): with
// MSAA, each pixel's first sample, as the cel outlines read it
layout(set = 0, binding = 0) uniform sampler2DMS sDepth;

void main()
{
	gl_FragDepth = texelFetch(sDepth, ivec2(gl_FragCoord.xy), 0).r;
}
