// optech2: effect shaders on models (M3), shared by Vulkan (model.frag
// includes it) and OpenGL 3 (gen_gl3_modelfx.py embeds it). A game picks one
// per entity with the "fx" net field; the engine passes:
//   fx       id (1 frozen, 2 burning, 3 shock, 4 dissolve, 5 hologram, 6 ghost, 7 glow,
//            8 shield, 9 shield break, 10 paint, 11 fireball),
//            amount 0 to 1, time in seconds, w 1 when drawn as a shell (the shield's floating bubble)
//   fxColor  the effect's colour (the game's, or the effect's own)
//   fxShape  a mod's tuning (effects.txt): x speed, y pattern size, z rim glow; 0 = 1 (as built)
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

// a hex grid on a 2D plane: xy the point from its cell's middle, zw the cell's id
vec4 FxHexCell(vec2 p)
{
	const vec2 step2 = vec2(1.0, 1.7320508);
	vec2 a = mod(p, step2) - step2 * 0.5;
	vec2 b = mod(p - step2 * 0.5, step2) - step2 * 0.5;
	vec2 local = (dot(a, a) < dot(b, b)) ? a : b;

	return vec4(local, p - local);
}

// 0 in a hex cell's middle to 0.5 at its edge
float FxHexEdge(vec2 local)
{
	local = abs(local);
	return max(dot(local, vec2(0.5, 0.8660254)), local.x);
}

vec3 ModelFx(vec3 color, vec3 worldPos, vec3 viewOrigin, vec4 fx, vec3 fxColor, vec4 fxShape)
{
	int id = int(fx.x + 0.5);
	float amount = clamp(fx.y, 0.0, 1.0);
	// optech2: a mod's tuning (0 = as built): faster or slower, bigger or smaller patterns, more or less rim
	float speed = (fxShape.x > 0.0) ? fxShape.x : 1.0;
	float patternSize = (fxShape.y > 0.0) ? fxShape.y : 1.0;
	float rimScale = (fxShape.z > 0.0) ? fxShape.z : 1.0;
	float time = fx.z * speed;

	if (id <= 0 || amount <= 0.0)
	{
		return color;
	}

	vec3 normal = normalize(cross(dFdx(worldPos), dFdy(worldPos)));
	vec3 toView = normalize(viewOrigin - worldPos);
	// 1 at the edges as seen, 0 facing the view
	float rim = pow(1.0 - abs(dot(normal, toView)), 2.0) * rimScale;
	// the patterns (noise, bands, hex cells) are laid out on this: the world position, pattern size apart
	vec3 patternPos = worldPos / patternSize;
	float luma = dot(color, vec3(0.299, 0.587, 0.114));

	if (id == 1)
	{
		// frozen: ice blue, frosted edges, a few glints
		vec3 ice = mix(color, vec3(luma) * vec3(0.6, 0.85, 1.15) + vec3(0.06, 0.1, 0.16), 0.85);
		float frost = smoothstep(0.45, 0.8, FxNoise(patternPos * 0.35));
		float glint = step(0.965, FxNoise(patternPos * 1.7 + vec3(0.0, 0.0, floor(time * 6.0))));

		ice += fxColor * (rim * 0.9 + frost * 0.25) + vec3(glint * 0.6);
		return mix(color, ice, amount);
	}

	if (id == 2)
	{
		// burning: charred, with flame bands crawling up and a bright rim
		float flame = FxNoise(patternPos * 0.12 + vec3(0.0, 0.0, -time * 2.5));
		float bands = smoothstep(0.55, 0.85, flame);
		float flicker = 0.8 + 0.2 * sin(time * 23.0 + patternPos.z * 0.3);
		vec3 burnt = color * (1.0 - 0.55 * amount);

		return burnt + fxColor * (bands * 1.2 + rim * 0.6) * amount * flicker;
	}

	if (id == 3)
	{
		// shock: thin arcs crawling over the body, flickering on and off
		float field = FxNoise(patternPos * 0.18 + vec3(time * 5.0, -time * 4.0, time * 3.0));
		float arcs = 1.0 - smoothstep(0.0, 0.025, abs(field - 0.5));
		float flicker = step(0.35, fract(sin(floor(time * 18.0) * 12.9898) * 43758.5453));

		return color + fxColor * (arcs * 1.1 + rim * 0.35) * amount * (0.5 + 0.5 * flicker);
	}

	if (id == 4)
	{
		// dissolve: burns away by noise as the amount goes up, with a glowing edge
		float n = FxNoise(patternPos * 0.12);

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
		float lines = 0.55 + 0.45 * step(0.5, fract(patternPos.z * 0.25 - time * 1.5));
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

	if (id == 8 || id == 9)
	{
		// shield: an energy skin of hex cells (picked by the facet's facing), a light sweeping up;
		// break: the cells crackle bright and blink out as the amount drops
		vec3 facing = abs(normal);
		vec2 plane = (facing.z > max(facing.x, facing.y)) ? patternPos.xy : ((facing.x > facing.y) ? patternPos.yz : patternPos.xz);
		vec4 cell = FxHexCell(plane * 0.16);
		float edge = smoothstep(0.38, 0.48, FxHexEdge(cell.xy));
		float sweep = smoothstep(0.85, 1.0, fract(time * 0.8 - patternPos.z * 0.015));

		bool onShell = fx.w > 0.5;

		if (id == 9)
		{
			float alive = step(1.0 - amount, FxHash(vec3(cell.zw * 7.0, 3.0)));
			float flicker = step(0.4, FxHash(vec3(cell.zw * 13.0, floor(time * 24.0))));

			if (onShell)
			{
				// the bubble comes apart: dead cells gone, the rest crackling
				if (alive * flicker < 0.5)
				{
					discard;
				}

				return fxColor * (edge * 1.4 + 0.45);
			}

			return color + fxColor * (edge * 1.4 + 0.2) * alive * flicker + fxColor * rim * amount * 0.6;
		}

		if (onShell)
		{
			// a cage of hex edges floating off the body, solid toward its outline and in the sweep
			if (edge < 0.5 && rim < 0.3 && sweep < 0.4)
			{
				discard;
			}

			return fxColor * (edge * 1.1 + rim * 0.8 + sweep * 0.5 + 0.25) * (0.4 + 0.6 * amount);
		}

		return color + fxColor * (edge * 1.3 + rim * 0.9 + sweep * 0.6 + 0.08) * amount;
	}

	if (id == 10)
	{
		// paint: recoloured to the colour by brightness, keeping the texture's detail, with a pulsing rim
		// (q2arpg: red and white loot chests; team colours)
		float pulse = 0.75 + 0.25 * sin(time * 4.0);
		vec3 painted = fxColor * (luma * 1.6 + 0.06);

		return mix(color, painted, 0.85 * amount) + fxColor * (rim * 1.4 + 0.1) * amount * pulse;
	}

	if (id == 11)
	{
		// fireball (explosions): toon bands from white-hot where it faces you, through yellow and orange,
		// to smoke at the edges; the amount is its age (0 new, 1 gone): it cools, darkens and breaks apart
		float facing = 1.0 - rim;
		float churn = FxNoise(patternPos * 0.09 + vec3(0.0, 0.0, -time * 2.0));
		float heat = clamp(facing * 0.75 + (churn - 0.5) * 0.9 - amount * 1.2, 0.0, 1.0);

		if (churn + facing * 0.25 < amount * 1.3 - 0.15)
		{
			discard;
		}

		heat = floor(heat * 4.0 + 0.5) / 4.0;

		// the bands from the colour: fire's (1, 0.55, 0.1) gives yellow and orange; an element's its own hues
		vec3 hot = min(fxColor * vec3(1.1, 1.4, 1.5) + vec3(0.0, 0.0, 0.0), vec3(1.5));
		vec3 core = mix(hot, vec3(1.15, 1.1, 0.95), 0.7);
		vec3 outer = fxColor * vec3(0.95, 0.7, 0.5);
		vec3 smoke = mix(mix(vec3(0.28, 0.12, 0.06), fxColor * 0.3, 0.4), vec3(0.12, 0.11, 0.1), amount);
		vec3 fire = (heat > 0.7) ? core : (heat > 0.45) ? hot : (heat > 0.2) ? outer : smoke;

		return fire * (0.85 + 0.15 * luma);
	}

	if (id == 6)
	{
		// ghost: pale, glowing at the edges (drawn see-through)
		vec3 ghost = fxColor * (0.35 + luma * 0.6 + rim * 1.4);

		return mix(color, ghost, amount);
	}

	return color;
}
