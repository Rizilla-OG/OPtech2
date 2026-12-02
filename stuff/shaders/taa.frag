#version 450
#extension GL_ARB_separate_shader_objects : enable

// optech2: TAA, temporal anti-aliasing (vk_taa.c, M3.5). The camera shifts by
// a different sub-pixel amount each frame; this pass blends the new frame into
// the frames before (the history), found again through the motion vectors, so
// edges are sampled at many spots over a few frames.
//   - the motion of the nearest thing around the pixel (3x3) picks where to
//     read the history, so the edges of moving things move with them
//   - the history is read with a sharp (Catmull-Rom) filter, so it doesn't
//     blur a little more every frame
//   - it is pulled into the range of colours around the pixel this frame
//     (variance clipping in YCoCg), so what was uncovered or changed doesn't
//     leave a ghost
//   - both are weighted by 1 / (1 + brightness) (Karis), so one bright pixel
//     doesn't flicker

layout(set = 0, binding = 0) uniform sampler2D sCurrent; // the world just drawn, texel by texel
layout(set = 1, binding = 0) uniform sampler2D sHistory; // the result the frame before, filtered
layout(set = 2, binding = 0) uniform sampler2D sMotion;  // motion vectors, texel by texel
layout(set = 3, binding = 0) uniform sampler2D sDepth;   // the world depth, texel by texel

layout(set = 4, binding = 0) uniform TaaParams
{
	vec4 viewport;    // the world view's x, y, width, height in pixels
	vec4 historySize; // the history image's width, height, 1 / width, 1 / height
	vec4 params;      // x: 1 = no history yet (start over), y: how much of this frame goes in (0.1)
} taa;

layout(location = 0) out vec4 outColor;

vec3 RgbToYCoCg(vec3 c)
{
	return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25)));
}

vec3 YCoCgToRgb(vec3 c)
{
	return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

vec3 Fetch(ivec2 pixel)
{
	ivec2 low = ivec2(taa.viewport.xy), high = ivec2(taa.viewport.xy + taa.viewport.zw) - ivec2(1);

	return texelFetch(sCurrent, clamp(pixel, low, high), 0).rgb;
}

// a history position in pixels, kept inside the world view (the history
// image holds nothing outside it), to texture coordinates
vec2 HistoryAt(vec2 pixel)
{
	return clamp(pixel, taa.viewport.xy + 0.5, taa.viewport.xy + taa.viewport.zw - 0.5) * taa.historySize.zw;
}

// the history at a pixel position, Catmull-Rom from 5 filtered reads
// (the corners left out; Jimenez, "Filmic SMAA")
vec3 History(vec2 position)
{
	vec2 center = floor(position - 0.5) + 0.5;
	vec2 f = position - center;
	vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
	vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
	vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
	vec2 w3 = f * f * (-0.5 + 0.5 * f);
	vec2 w12 = w1 + w2;
	vec2 at0 = HistoryAt(center - 1.0);
	vec2 at3 = HistoryAt(center + 2.0);
	vec2 at12 = HistoryAt(center + w2 / w12);
	vec3 sum = textureLod(sHistory, vec2(at12.x, at0.y), 0.0).rgb * (w12.x * w0.y) +
			   textureLod(sHistory, vec2(at0.x, at12.y), 0.0).rgb * (w0.x * w12.y) +
			   textureLod(sHistory, at12, 0.0).rgb * (w12.x * w12.y) +
			   textureLod(sHistory, vec2(at3.x, at12.y), 0.0).rgb * (w3.x * w12.y) +
			   textureLod(sHistory, vec2(at12.x, at3.y), 0.0).rgb * (w12.x * w3.y);
	float weight = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;

	return max(sum / weight, vec3(0.0));
}

float Luma(vec3 c)
{
	return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	vec3 current = Fetch(pixel);
	vec3 mean = vec3(0.0), meanSquared = vec3(0.0);
	float closest = 2.0;
	ivec2 closestOffset = ivec2(0);

	// the neighbourhood: its colour range, and its nearest point
	for (int y = -1; y <= 1; y++)
	{
		for (int x = -1; x <= 1; x++)
		{
			ivec2 at = pixel + ivec2(x, y);
			vec3 c = RgbToYCoCg(Fetch(at));
			float depth = texelFetch(sDepth, clamp(at, ivec2(0), textureSize(sDepth, 0) - ivec2(1)), 0).r;

			mean += c;
			meanSquared += c * c;

			if (depth < closest)
			{
				closest = depth;
				closestOffset = ivec2(x, y);
			}
		}
	}

	vec2 motion = texelFetch(sMotion, clamp(pixel + closestOffset, ivec2(0), textureSize(sMotion, 0) - ivec2(1)), 0).xy;
	vec2 uv = (gl_FragCoord.xy - taa.viewport.xy) / taa.viewport.zw;
	vec2 previousUv = uv + motion;

	// nothing to blend with: the first frame, or a pixel that came in from off screen
	if ((taa.params.x > 0.5) || any(lessThan(previousUv, vec2(0.0))) || any(greaterThan(previousUv, vec2(1.0))))
	{
		outColor = vec4(current, 1.0);
		return;
	}

	vec3 history = RgbToYCoCg(History(taa.viewport.xy + previousUv * taa.viewport.zw));

	// variance clipping: pull the history towards the neighbourhood's mean
	// until it is inside its range (a box of 1.25 standard deviations)
	mean /= 9.0;
	vec3 sigma = sqrt(max(meanSquared / 9.0 - mean * mean, vec3(0.0)));
	vec3 extent = 1.25 * sigma + vec3(0.0001);
	vec3 offset = history - mean;
	vec3 units = abs(offset / extent);
	float outside = max(units.x, max(units.y, units.z));

	if (outside > 1.0)
	{
		history = mean + offset / outside;
	}

	history = YCoCgToRgb(history);

	// blend, each weighted by 1 / (1 + brightness)
	float currentWeight = taa.params.y / (1.0 + Luma(current));
	float historyWeight = (1.0 - taa.params.y) / (1.0 + Luma(history));
	vec3 result = (current * currentWeight + history * historyWeight) / (currentWeight + historyWeight);

	outColor = vec4(result, 1.0);
}
