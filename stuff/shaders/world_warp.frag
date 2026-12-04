#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : require

// Underwater screen warp effect similar to what software renderer provides.
// Pixel size to simulate lower screen resolutions is used to restore world to full screen size.

layout(push_constant) uniform PushConstant
{
	layout(offset = 68) float time;
	layout(offset = 72) float scale;
	layout(offset = 76) float scrWidth;
	layout(offset = 80) float scrHeight;
	layout(offset = 84) float offsetX;
	layout(offset = 88) float offsetY;
	layout(offset = 92) float pixelSize;
	layout(offset = 96) float refdefX;
	layout(offset = 100) float refdefY;
	layout(offset = 104) float refdefWidth;
	layout(offset = 108) float refdefHeight;
	layout(offset = 112) float upscaler; // optech2: 1 = AMD FSR 1 (EASU) when the world was drawn smaller
	layout(offset = 116) float celOutline; // optech2: cel shading outline width in screen pixels, 0: off
	layout(offset = 120) float zNear;
	layout(offset = 124) float zFar;
} pc;

layout(set = 0, binding = 0) uniform sampler2D sTexture;
// optech2: the world depth (cel outlines); with MSAA it's multisampled, read
// at its first sample (world_warp_ms: built with MSAA_DEPTH)
#ifdef MSAA_DEPTH
layout(set = 1, binding = 0) uniform sampler2DMS sDepth;
#else
layout(set = 1, binding = 0) uniform sampler2D sDepth;
#endif

// optech2: 1 / distance at a world pixel: it changes linearly across any flat
// surface on screen, so its second difference is zero there and jumps at
// creases, corners and silhouettes
float InverseDistance(ivec2 p)
{
#ifdef MSAA_DEPTH
	ivec2 size = textureSize(sDepth);
#else
	ivec2 size = textureSize(sDepth, 0);
#endif
	float d = texelFetch(sDepth, clamp(p, ivec2(0), size - ivec2(1)), 0).r;
	float ndc = d * 2.0 - 1.0;
	return (pc.zFar + pc.zNear - ndc * (pc.zFar - pc.zNear)) / (2.0 * pc.zNear * pc.zFar);
}

// optech2: cel shading's line style (R_CelStyle): ink colour; silhouette width,
// corner width, wobble, its wavelength (screen pixels); the view's turn (screen pixels)
layout(set = 2, binding = 0) uniform CelStyle
{
	vec4 ink;
	vec4 widths;
	vec4 anchor;
} cel;

float CelHash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// smooth noise, 0 to 1
float CelNoise(vec2 p)
{
	vec2 cell = floor(p), f = fract(p);

	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(CelHash(cell), CelHash(cell + vec2(1.0, 0.0)), f.x),
		mix(CelHash(cell + vec2(0.0, 1.0)), CelHash(cell + vec2(1.0, 1.0)), f.x), f.y);
}

// optech2: how much the slope of 1/distance turns at p, sampled r pixels out
// (0 to 1): on a flat surface it's the same on both sides from any angle, so
// this is 0 there and high at corners and silhouettes however they're seen.
// bend: how hard 1/distance bends there (high where it jumps: silhouettes).
float CelCorner(ivec2 p, int r, float c, out float bend)
{
	float left = InverseDistance(p - ivec2(r, 0)), right = InverseDistance(p + ivec2(r, 0));
	float up = InverseDistance(p - ivec2(0, r)), down = InverseDistance(p + ivec2(0, r));
	// slopes this small count as flat (a face turned towards the view, depth noise)
	float flatSlope = 0.002 * c * float(r);
	float across = abs((right - c) - (c - left)) / (abs(right - c) + abs(c - left) + flatSlope);
	float upDown = abs((down - c) - (c - up)) / (abs(down - c) + abs(c - up) + flatSlope);

	bend = abs(left + right + up + down - 4.0 * c) / max(c, 1e-6);
	return max(across, upDown);
}

// optech2: how much of a line covers this world pixel (0 to 1): silhouettes
// (a corner where the distance also jumps) at the outline width, every corner
// at the corner width; a wobble samples them a little off, like a pen
float CelEdge(vec2 worldPixel)
{
	float pixelSize = max(pc.pixelSize, 0.25); // optech2: below 1 when the world is bigger than the screen
	float lines = 0.0;
	float bend;

	if (cel.widths.z > 0.0)
	{
		vec2 q = (worldPixel * pixelSize + cel.anchor.xy) / cel.widths.w;
		vec2 wobble = vec2(CelNoise(q), CelNoise(q + vec2(37.2, 11.7))) * 2.0 - 1.0;

		worldPixel += wobble * cel.widths.z / pixelSize;
	}

	ivec2 p = ivec2(worldPixel);
	float c = InverseDistance(p);

	if (cel.widths.x > 0.0)
	{
		float corner = CelCorner(p, max(1, int(round(cel.widths.x / pixelSize))), c, bend);

		lines = smoothstep(0.35, 0.6, corner) * smoothstep(0.04, 0.12, bend);
	}

	if (cel.widths.y > 0.0)
	{
		lines = max(lines, smoothstep(0.35, 0.6, CelCorner(p, max(1, int(round(cel.widths.y / pixelSize))), c, bend)));
	}

	return lines;
}

// optech2: AMD FidelityFX Super Resolution 1 (MIT licence, LICENSE-FidelityFX-FSR.txt), its edge adaptive
// upscale. The world buffer has an unnormalized sampler (no gathers), so the 2x2 gathers read texels.
#define A_GPU 1
#define A_GLSL 1
#include "ffx_a.h"
#define FSR_EASU_F 1

vec4 GatherChannel(vec2 p, int channel)
{
	// p is the centre of a 2x2 texel block in normalized coordinates
	ivec2 size = textureSize(sTexture, 0);
	ivec2 base = clamp(ivec2(floor(p * vec2(size) - 0.5)), ivec2(0), size - ivec2(2));
	// textureGather order: (0,1) (1,1) (1,0) (0,0)
	return vec4(texelFetch(sTexture, base + ivec2(0, 1), 0)[channel], texelFetch(sTexture, base + ivec2(1, 1), 0)[channel],
		texelFetch(sTexture, base + ivec2(1, 0), 0)[channel], texelFetch(sTexture, base, 0)[channel]);
}

AF4 FsrEasuRF(AF2 p) { return GatherChannel(p, 0); }
AF4 FsrEasuGF(AF2 p) { return GatherChannel(p, 1); }
AF4 FsrEasuBF(AF2 p) { return GatherChannel(p, 2); }

#include "ffx_fsr1.h"

layout(location = 0) out vec4 fragmentColor;

#define PI 3.14159265358979323846

void main()
{
	vec2 scrSize = vec2(pc.scrWidth, pc.scrHeight);
	vec2 fragCoord = (gl_FragCoord.xy - vec2(pc.offsetX, pc.offsetY));
	vec2 uv = fragCoord / scrSize;

	float xMin = pc.refdefX;
	float xMax = pc.refdefX + pc.refdefWidth;
	float yMin = pc.refdefY;
	float yMax = pc.refdefY + pc.refdefHeight;

	if (pc.time > 0 && fragCoord.x > xMin && fragCoord.x < xMax && fragCoord.y > yMin && fragCoord.y < yMax)
	{
		float sx = pc.scale - abs(pc.scrWidth  / 2.0 - fragCoord.x) * 2.0 / pc.scrWidth;
		float sy = pc.scale - abs(pc.scrHeight / 2.0 - fragCoord.y) * 2.0 / pc.scrHeight;
		float xShift = 2.0 * pc.time + uv.y * PI * 10;
		float yShift = 2.0 * pc.time + uv.x * PI * 10;
		vec2 distortion = vec2(sin(xShift) * sx, sin(yShift) * sy) * 0.00666;

		uv += distortion;
	}

	// optech2: FSR 1 upscale of the smaller world image (not underwater: that warp moves every pixel)
	if (pc.upscaler > 0.5 && pc.pixelSize > 1.0 && pc.time <= 0.0)
	{
		AU4 con0, con1, con2, con3;
		AF3 color;
		vec2 inputSize = vec2(textureSize(sTexture, 0));

		FsrEasuCon(con0, con1, con2, con3, pc.scrWidth / pc.pixelSize, pc.scrHeight / pc.pixelSize,
			inputSize.x, inputSize.y, pc.scrWidth, pc.scrHeight);
		FsrEasuF(color, AU2(fragCoord), con0, con1, con2, con3);
		if (pc.celOutline > 0.0)
		{
			color = mix(color, cel.ink.rgb, CelEdge(fragCoord / pc.pixelSize));
		}
		fragmentColor = vec4(color, 1.0);
		return;
	}

	// optech2: a world drawn bigger than the screen (r_renderscale above 1):
	// each screen pixel is the average of the world pixels it covers, part
	// pixels by how much of them it covers (supersampling)
	if (pc.pixelSize < 1.0)
	{
		ivec2 size = textureSize(sTexture, 0);
		float footprint = 1.0 / pc.pixelSize;
		vec2 centre = uv * scrSize * footprint;
		vec2 lo = centre - vec2(footprint * 0.5), hi = centre + vec2(footprint * 0.5);
		ivec2 first = ivec2(floor(lo)), last = ivec2(ceil(hi)) - ivec2(1);
		vec3 sum = vec3(0.0);
		float total = 0.0;

		for (int y = first.y; y <= last.y; y++)
		{
			float wy = min(hi.y, float(y + 1)) - max(lo.y, float(y));

			for (int x = first.x; x <= last.x; x++)
			{
				float w = (min(hi.x, float(x + 1)) - max(lo.x, float(x))) * wy;

				sum += texelFetch(sTexture, clamp(ivec2(x, y), ivec2(0), size - ivec2(1)), 0).rgb * w;
				total += w;
			}
		}

		fragmentColor = vec4(sum / max(total, 1e-6), 1.0);

		if (pc.celOutline > 0.0)
		{
			fragmentColor.rgb = mix(fragmentColor.rgb, cel.ink.rgb, CelEdge(centre));
		}
		return;
	}

	uv /= pc.pixelSize;

	uv = clamp(uv * scrSize, vec2(0.0, 0.0), scrSize - vec2(0.5, 0.5));

	fragmentColor = textureLod(sTexture, uv, 0.0);

	// optech2: cel shading outlines
	if (pc.celOutline > 0.0)
	{
		fragmentColor.rgb = mix(fragmentColor.rgb, cel.ink.rgb, CelEdge(uv));
	}
}
