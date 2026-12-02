#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: motion vectors from the camera's own movement (M3.5). For every pixel
// of the world view, its depth is turned back into a point in the world and
// projected with the previous frame's camera: the difference is how far that
// point moved on screen. Stored as (previous - current) in texture coordinates
// (0..1 across the view), what TAA and FSR 2 read. Moving things (models, doors)
// are drawn over this by their own pass.

// the world depth, fetched texel by texel
layout(set = 0, binding = 0) uniform sampler2D sDepth;

layout(set = 1, binding = 0) uniform MotionView
{
	mat4 reproject;  // current clip space -> previous clip space
	vec4 viewport;   // the world view's x, y, width, height in pixels
	vec4 params;     // x: 1 = show them as colours (r_motionvectors 2), y: how much to scale them for that
	vec4 jitter;     // TAA's camera shift in NDC: xy this frame's, zw the frame before's (taken out)
} motionView;

layout(location = 0) out vec4 outMotion;

void main()
{
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	float depth = texelFetch(sDepth, clamp(pixel, ivec2(0), textureSize(sDepth, 0) - ivec2(1)), 0).r;
	vec2 ndc = (gl_FragCoord.xy - motionView.viewport.xy) / motionView.viewport.zw * 2.0 - 1.0;
	vec4 previous = motionView.reproject * vec4(ndc, depth, 1.0);
	vec2 motion = ((previous.xy / previous.w - motionView.jitter.zw) - (ndc - motionView.jitter.xy)) * 0.5;

	if (motionView.params.x > 0.5)
	{
		// grey: still; red/green: moving along x/y
		outMotion = vec4(clamp(0.5 + motion * motionView.params.y, 0.0, 1.0), 0.5, 1.0);
	}
	else
	{
		outMotion = vec4(motion, 0.0, 0.0);
	}
}
