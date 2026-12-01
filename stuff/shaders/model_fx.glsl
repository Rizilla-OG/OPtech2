// optech2: effect shaders on models (M3), shared by Vulkan (model.frag
// includes it) and OpenGL 3 (gen_gl3_modelfx.py embeds it). A game picks one
// per entity with the "fx" net field; the engine passes:
//   fx       id (1 frozen, 2 burning, 3 shock, 4 dissolve, 5 hologram, 6 ghost, 7 glow),
//            amount 0 to 1, time in seconds
//   fxColor  the effect's colour (the game's, or the effect's own)
// worldPos is the fragment's position in the world, viewOrigin the camera's.
// Quake's models carry no normals for this, so the surface's direction comes
// from how worldPos changes across the screen (flat facets, which suits the
// stylised look). Returns the new colour; may discard (dissolve).

float FxHash(vec3 p)
{
	p = fract(p * 0.3183099 + 0.1);
	p *= 17.0;
	return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// smooth 3D value noise, 0 to 1
float FxNoise(vec3 p)
{
	vec3 cell = floor(p);
	vec3 f = fract(p);

	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(FxHash(cell), FxHash(cell + vec3(1.0, 0.0, 0.0)), f.x),
				   mix(FxHash(cell + vec3(0.0, 1.0, 0.0)), FxHash(cell + vec3(1.0, 1.0, 0.0)), f.x), f.y),
		mix(mix(FxHash(cell + vec3(0.0, 0.0, 1.0)), FxHash(cell + vec3(1.0, 0.0, 1.0)), f.x),
			mix(FxHash(cell + vec3(0.0, 1.0, 1.0)), FxHash(cell + vec3(1.0, 1.0, 1.0)), f.x), f.y),
		f.z);
}

vec3 ModelFx(vec3 color, vec3 worldPos, vec3 viewOrigin, vec4 fx, vec3 fxColor)
{
	int id = int(fx.x + 0.5);
	float amount = clamp(fx.y, 0.0, 1.0);
	float time = fx.z;

	if (id <= 0 || amount <= 0.0)
	{
		return color;
	}

	vec3 normal = normalize(cross(dFdx(worldPos), dFdy(worldPos)));
	vec3 toView = normalize(viewOrigin - worldPos);
	// 1 at the edges as seen, 0 facing the view
	float rim = pow(1.0 - abs(dot(normal, toView)), 2.0);
	float luma = dot(color, vec3(0.299, 0.587, 0.114));

	if (id == 1)
	{
		// frozen: ice blue, frosted edges, a few glints
		vec3 ice = mix(color, vec3(luma) * vec3(0.6, 0.85, 1.15) + vec3(0.06, 0.1, 0.16), 0.85);
		float frost = smoothstep(0.45, 0.8, FxNoise(worldPos * 0.35));
		float glint = step(0.965, FxNoise(worldPos * 1.7 + vec3(0.0, 0.0, floor(time * 6.0))));

		ice += fxColor * (rim * 0.9 + frost * 0.25) + vec3(glint * 0.6);
		return mix(color, ice, amount);
	}

	if (id == 2)
	{
		// burning: charred, with flame bands crawling up and a bright rim
		float flame = FxNoise(worldPos * 0.12 + vec3(0.0, 0.0, -time * 2.5));
		float bands = smoothstep(0.55, 0.85, flame);
		float flicker = 0.8 + 0.2 * sin(time * 23.0 + worldPos.z * 0.3);
		vec3 burnt = color * (1.0 - 0.55 * amount);

		return burnt + fxColor * (bands * 1.2 + rim * 0.6) * amount * flicker;
	}

	if (id == 3)
	{
		// shock: thin arcs crawling over the body, flickering on and off
		float field = FxNoise(worldPos * 0.18 + vec3(time * 5.0, -time * 4.0, time * 3.0));
		float arcs = 1.0 - smoothstep(0.0, 0.025, abs(field - 0.5));
		float flicker = step(0.35, fract(sin(floor(time * 18.0) * 12.9898) * 43758.5453));

		return color + fxColor * (arcs * 1.1 + rim * 0.35) * amount * (0.5 + 0.5 * flicker);
	}

	if (id == 4)
	{
		// dissolve: burns away by noise as the amount goes up, with a glowing edge
		float n = FxNoise(worldPos * 0.12);

		if (n < amount)
		{
			discard;
		}

		float edge = 1.0 - smoothstep(0.0, 0.08, n - amount);
		return color + fxColor * edge * 2.0;
	}

	if (id == 5)
	{
		// hologram: one colour, scanlines running up, bright edges (drawn see-through)
		float lines = 0.55 + 0.45 * step(0.5, fract(worldPos.z * 0.25 - time * 1.5));
		vec3 holo = fxColor * (luma * 1.4 + rim * 1.2) * lines;

		return mix(color, holo, amount);
	}

	if (id == 7)
	{
		// glow: a soft pulsing light at the edges and a touch of the colour (loot by rarity)
		float pulse = 0.75 + 0.25 * sin(time * 4.0);
		vec3 tinted = mix(color, color * 0.7 + fxColor * luma * 1.2, 0.35 * amount);

		return tinted + fxColor * (rim * 1.6 + 0.12) * amount * pulse;
	}

	if (id == 6)
	{
		// ghost: pale, glowing at the edges (drawn see-through)
		vec3 ghost = fxColor * (0.35 + luma * 0.6 + rim * 1.4);

		return mix(color, ghost, amount);
	}

	return color;
}
