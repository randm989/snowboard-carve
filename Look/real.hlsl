// The one thing in the game that isn't ink: a cut stone, what it stands on, and the light it throws. The browser page and
// Unreal compile this same text. Each defines TEX, NOISE(uv) and DEPTH(uv) first, as for ink.hlsl, which stays as it is:
// the picture is made into ink, and `Shine` goes over it. All places are metres on the simulation's axes.

#define GEM_RINGS 5
#define GEM_WIDE 0.088

// A cut stone is what is left between flat faces. Ring by ring from the top down, eight to a ring: which way the face looks and
// how far it is from the middle, in units of GEM_WIDE. The same numbers are in core/Gem.h, which makes the mesh.
float4 GemFace(int ring, int i)
{
	float tilt = ring == 0 ? 0.49 : ring == 1 ? 0.80 : ring == 2 ? 1.5708 : ring == 3 ? 2.13 : 2.48;
	float away = ring == 0 ? 0.560 : ring == 1 ? 0.750 : ring == 2 ? 0.950 : ring == 3 ? 0.905 : 0.800;
	float turn = (float(i) + ((ring == 0 || ring == 3) ? 0.5 : 0.0)) * 0.785398;
	return float4(sin(tilt) * cos(turn), sin(tilt) * sin(turn), cos(tilt), away);
}

// How far on the light meets a face from inside, and that face.
float GemLeaves(float3 p, float3 d, out float3 n)
{
	float far_ = 9.0;
	n = float3(0.0, 0.0, 1.0);
	if (d.z > 0.0) { far_ = (0.46 - p.z) / d.z; } // the flat top
	for (int ring = 0; ring < GEM_RINGS; ring++)
	{
		for (int i = 0; i < 8; i++)
		{
			float4 f = GemFace(ring, i);
			float toward = dot(f.xyz, d);
			if (toward > 0.0001)
			{
				float t = (f.w - dot(f.xyz, p)) / toward;
				if (t < far_) { far_ = t; n = f.xyz; }
			}
		}
	}
	return max(far_, 0.0);
}

// What the stone sees of the room: old boards, a window and the open door with the snow outside.
float3 GemRoom(float3 d)
{
	float window = smoothstep(0.30, 0.22, abs(d.x - 0.1)) * smoothstep(0.30, 0.22, abs(d.z - 0.22)) * step(0.0, d.y) * step(0.03, abs(d.x - 0.1)) * step(0.03, abs(d.z - 0.22));
	float door = smoothstep(0.32, 0.22, abs(d.y + 0.15)) * smoothstep(0.75, 0.55, abs(d.z)) * step(0.0, -d.x);
	float beams = 0.5 + 0.5 * sin(d.z * 26.0);
	float3 wood = float3(0.055, 0.045, 0.040) * (0.5 + beams * 0.7) + float3(0.02, 0.025, 0.035) * saturate(d.z + 0.4);
	// Glints of its own light on whatever is about, which is what makes a cut stone flash as it turns.
	float3 at = d * 5.5, cell = floor(at), from = frac(at) - 0.5;
	float luck = frac(sin(dot(cell, float3(12.99, 78.23, 37.72))) * 4375.85);
	float glints = step(0.72, luck) * smoothstep(0.34, 0.12, length(from)) * (0.6 + 2.6 * frac(luck * 37.0));
	return wood + float3(0.95, 1.05, 1.20) * (3.4 * window + 2.2 * door + 1.5 * glints);
}

// The lights that move about in it.
float GemSoul(float3 p, float3 d, float reach, int i, float seconds)
{
	float k = float(i) * 2.399, t = seconds * (0.23 + 0.05 * float(i));
	float3 at = float3(0.50 * sin(t + k), 0.50 * cos(t * 0.8 + k * 1.7), 0.10 + 0.26 * sin(t * 0.6 + k * 2.3) - 0.12);
	float along = clamp(dot(at - p, d), 0.0, reach);
	float3 off = p + d * along - at;
	return exp(-dot(off, off) * 420.0) + 0.16 * exp(-dot(off, off) * 40.0);
}

// p: on the stone, from its middle. n: the face. d: the way the eye looks. All as the stone lies.
float3 GemColour(float3 p, float3 n, float3 d, float glow, float seconds)
{
	p = p / GEM_WIDE;
	float bare = pow(1.0 - saturate(-dot(d, n)), 5.0);
	float mirror = 0.05 + 0.95 * bare;
	float3 through = float3(0.0, 0.0, 0.0);
	for (int c = 0; c < 3; c++) // red bends least and blue most: that is all the rainbow there is
	{
		float bends = c == 0 ? 1.56 : c == 1 ? 1.61 : 1.68;
		float thick = c == 0 ? 1.25 : c == 1 ? 0.62 : 0.10; // how much of each the stone keeps
		float shines = c == 0 ? 0.03 : c == 1 ? 0.20 : 0.95;
		float3 at = p, way = refract(d, n, 1.0 / bends);
		float left = 1.0, sum = 0.0;
		for (int hop = 0; hop < 5; hop++)
		{
			float3 face;
			float run = GemLeaves(at, way, face);
			float soul = 0.0;
			if (hop < 3) { for (int i = 0; i < 6; i++) { soul += GemSoul(at, way, run, i, seconds); } }
			sum += left * glow * (shines * 0.055 * run + soul * (0.50 + shines * 0.8) * 1.5);
			left *= exp(-thick * run);
			at += way * run;
			float3 outside = refract(way, -face, bends);
			if (dot(outside, outside) > 0.01)
			{
				float back = 0.05 + 0.95 * pow(1.0 - saturate(dot(outside, face)), 5.0);
				float3 seen = GemRoom(outside);
				sum += left * (1.0 - back) * (c == 0 ? seen.r : c == 1 ? seen.g : seen.b);
				left *= back;
			}
			way = reflect(way, -face);
			if (left < 0.02) { break; }
		}
		if (c == 0) { through.r = sum; } else if (c == 1) { through.g = sum; } else { through.b = sum; }
	}
	return through * (1.0 - mirror) + GemRoom(reflect(d, n)) * mirror;
}

// The light it throws, by the way it goes: bright lines as under water, each with a rainbow along its edge, slowly turning.
float3 Prism(TEX, float3 way, float seconds)
{
	float2 u = float2(atan2(way.y, way.x) / 6.2831853, way.z * 0.45);
	float3 lines_ = float3(0.0, 0.0, 0.0);
	for (int c = 0; c < 3; c++)
	{
		float2 at = u + float2(0.0034, 0.0056) * (float(c) - 1.0);
		float a = NOISE(at * float2(1.0, 0.9) + float2(seconds * 0.006, 0.13)).r, b = NOISE(at * float2(2.0, 1.7) + float2(-seconds * 0.009, 0.61)).r;
		float ridge = 1.0 - saturate(abs(a + 0.55 * (b - 0.5) - 0.5) * 10.0), second = 1.0 - saturate(abs(b + 0.4 * (a - 0.5) - 0.52) * 12.0);
		float v = ridge * ridge * 1.5 + second * second * 0.9;
		if (c == 0) { lines_.r = v; } else if (c == 1) { lines_.g = v; } else { lines_.b = v; }
	}
	return float3(0.10, 0.25, 0.66) + lines_ * float3(0.95, 1.00, 1.15);
}

// What of it reaches a surface. p: from the stone. n: the surface's own way out.
float3 GemLight(TEX, float3 p, float3 n, float glow, float seconds)
{
	float away = length(p);
	float3 way = p / max(away, 0.001);
	float faces = saturate(0.12 - 0.88 * dot(n, way));
	return Prism(TEXARGS, way, seconds) * (glow * faces * 2.6 / (0.22 + away * away * 0.70));
}

// How far the picture is no longer ink, 0 to 1. p: from the middle of where that is, r: how far it reaches. Its edge is ragged, like ink that creeps.
float Reality(TEX, float3 p, float r)
{
	float edge = NOISE(p.xy * 1.3 + p.z * float2(0.9, 1.7)).r - 0.5 + 0.4 * (NOISE(p.yx * 4.1 + p.z * 3.3).b - 0.5);
	return r <= 0.001 ? 0.0 : smoothstep(0.03, -0.03, length(p) + 0.42 * edge - r);
}

// Old stone by the window and the gem. paint: its colour, linear. rough: 0 to 1. p: from the gem, d: the way the eye looks.
float3 StoneColour(TEX, float3 p, float3 n, float3 d, float3 paint, float rough, float glow, float seconds)
{
	float3 toWindow = normalize(float3(-0.75, 0.35, 0.35)), light = GemLight(TEXARGS, p, n, glow, seconds);
	float3 lit = float3(0.055, 0.060, 0.072) * (0.7 + 0.5 * n.z) + float3(0.55, 0.60, 0.68) * saturate(dot(n, toWindow)) + light;
	float3 toGem = -normalize(p), half_ = normalize(toGem - d), halfWindow = normalize(toWindow - d);
	float tight = 2.0 / max(rough * rough * rough * rough, 0.002) - 2.0;
	float shine = (tight + 2.0) * 0.125, edge = 0.04 + 0.96 * pow(1.0 - saturate(dot(-d, half_)), 5.0);
	float3 gloss = light * pow(saturate(dot(n, half_)), tight) * shine * edge + float3(0.55, 0.60, 0.68) * pow(saturate(dot(n, halfWindow)), tight) * shine * 0.05;
	return paint * lit + gloss;
}

// Light of any strength onto a screen, the way film takes it.
float3 Filmed(float3 c)
{
	c = c * 1.15;
	c = saturate(c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14));
	return pow(c, float3(0.4545, 0.4545, 0.4545));
}

// Somebody stands in its light. who: their feet from the eye, and how tall; 0 is nobody.
float Blocked(float3 gem, float3 p, float4 who)
{
	if (who.w <= 0.0) { return 1.0; }
	float3 d = p - gem;
	float2 a = gem.xy - who.xy;
	float flat_ = max(dot(d.xy, d.xy), 0.0001), t = clamp(-dot(a, d.xy) / flat_, 0.0, 1.0);
	float2 off = a + d.xy * t;
	float high = (gem.z + d.z * t - who.z) / who.w; // 0 at the feet, 1 on top
	float wide = high > 0.86 ? 0.12 : high > 0.45 ? 0.23 : 0.17;
	float body = smoothstep(wide + 0.05 * t + 0.03, wide - 0.02, length(off)) * smoothstep(1.02, 0.98, high) * smoothstep(-0.02, 0.0, high);
	return 1.0 - 0.88 * body * step(t, 0.985 - 0.30 / sqrt(flat_ + 0.1)); // nobody is in their own shadow
}

// What of its light gets out of the cabin, for a place p from the stone: through the window, and round the door. way: which way the front looks.
// x: on the snow outside, y: on the front itself, where the panes and the cracks shine.
float2 Spill(float3 p, float2 way)
{
	float front = 2.65, out_ = dot(p.xy, way);
	float3 q = p * (front / max(out_, 0.5));  // where it came through the front
	float2 at = float2(dot(q.xy, float2(-way.y, way.x)), q.z);
	float2 pane = abs(at - float2(-1.02, 0.745)) - float2(0.42, 0.48), leaf = abs(at - float2(0.88, 0.365)) - float2(0.46, 0.90);
	float window = smoothstep(0.06, -0.04, max(pane.x, pane.y)), crack = smoothstep(0.05, 0.0, abs(max(leaf.x, leaf.y)));
	float through = max(window, 0.5 * crack);
	return through * float2(smoothstep(front + 0.5, front + 0.9, out_), smoothstep(0.32, 0.22, abs(out_ - front)));
}

// Over the finished ink. picture: what was drawn there, light of any strength where it is real, and k: how much it is that.
// gem: from the eye, and how strongly it shines. dim: how much darker the room is than the snow outside, 0 to 1, or 0 for a picture from outside.
// way: which way the cabin's front looks, or 0 where there is none round it and the light goes everywhere.
float3 Shine(TEX, float2 uv, float2 pixel, float3 inked, float3 picture, float k, float3 dir, float3 ahead, float3 across, float3 upward, float4 gem, float dim, float2 way, float seconds,
	float4 a, float4 b, float4 c, float4 d, float4 e, float4 f)
{
	float3 result = inked;
	if (gem.w > 0.0 || dim > 0.0)
	{
		float depth = DEPTH(uv), slant = max(dot(dir, ahead), 0.2);
		float3 view = ahead + (uv.x * 2.0 - 1.0) * across + (uv.y * 2.0 - 1.0) * upward, p = view * depth;
		float3 px = across * (2.0 * pixel.x), py = upward * (2.0 * pixel.y);
		float3 light = float3(0.0, 0.0, 0.0);
		if (gem.w > 0.0 && depth < 40.0)
		{
			// Which way the surface looks, from its neighbours, on the side where nothing juts out.
			float3 r = (view + px) * DEPTH(uv + float2(pixel.x, 0.0)) - p, l = p - (view - px) * DEPTH(uv - float2(pixel.x, 0.0));
			float3 u = (view + py) * DEPTH(uv + float2(0.0, pixel.y)) - p, o = p - (view - py) * DEPTH(uv - float2(0.0, pixel.y));
			float3 n = normalize(cross(dot(r, r) < dot(l, l) ? r : l, dot(u, u) < dot(o, o) ? u : o) + float3(0.0, 0.0, 0.000001));
			n = dot(n, dir) > 0.0 ? -n : n;
			float open = Blocked(gem.xyz, p, a) * Blocked(gem.xyz, p, b) * Blocked(gem.xyz, p, c) * Blocked(gem.xyz, p, d) * Blocked(gem.xyz, p, e) * Blocked(gem.xyz, p, f);
			light = GemLight(TEXARGS, p - gem.xyz, n, gem.w, seconds) * open;
			if (dim <= 0.0 && dot(way, way) > 0.5)
			{
				float2 spill = Spill(p - gem.xyz, way);
				light = light * spill.x * 5.0 + float3(0.25, 0.62, 1.6) * spill.y * gem.w * 1.6;
			}
		}
		// Paint that light falls on, and a little that hangs in the air of the room.
		float3 paint = result * (1.0 - dim) + (result * 0.86 + 0.05) * light;
		float lit = saturate(gem.w * 3.0);
		result = dim > 0.0 ? lerp(result * (1.0 - dim), 1.0 - exp(-1.25 * paint), lit) : 1.0 - (1.0 - saturate(result)) * exp(-1.25 * (result * 0.86 + 0.12) * light);
		// Snow is near white already, so blue on it has to take the other colours away.
		if (dim <= 0.0) result *= 1.0 - float3(0.55, 0.22, 0.0) * saturate(light.b);
	}
	result = lerp(result, Filmed(picture), k);
	if (gem.w > 0.0 && dim > 0.0)
	{
		// The glare round the stone itself.
		float away = DEPTH(uv) / max(dot(dir, ahead), 0.2), along = dot(gem.xyz, dir), far_ = length(gem.xyz);
		float3 off = gem.xyz - dir * along;
		float wide = dot(off, off), seen = smoothstep(-0.25, 0.05, away - along) * step(0.0, along);
		float3 side = normalize(cross(dir, float3(0.0, 0.0, 1.0)) + float3(0.0, 0.0001, 0.0));
		float turn = atan2(off.z, dot(off, side));
		float rays = NOISE(float2(turn / 6.2831853 * 2.0, seconds * 0.013)).r;
		float3 hue = 0.5 + 0.5 * cos(6.2831853 * (sqrt(wide) * 2.2 + rays * 0.5 + float3(0.0, 0.33, 0.67)));
		float3 glare = float3(0.30, 0.52, 1.0) * (0.32 * exp(-wide * 60.0) + 0.20 * exp(-sqrt(wide) * 3.6)) + hue * 0.20 * smoothstep(0.42, 0.72, rays) * exp(-sqrt(wide) * 3.4);
		glare *= gem.w * seen;
		result = 1.0 - (1.0 - saturate(result)) * exp(-1.3 * glare);
	}
	return result;
}

// A normal bent by its picture, without tangents: those come from how the place and the spot on the picture change over the screen.
float3 Bumped(float3 n, float3 bump, float3 px, float3 py, float2 ux, float2 uy)
{
	float3 a = cross(py, n), b = cross(n, px);
	float3 t = a * ux.x + b * uy.x, s = a * ux.y + b * uy.y;
	float most = max(max(dot(t, t), dot(s, s)), 0.0000000001);
	return normalize(n * bump.z + (t * bump.x + s * bump.y) * pow(most, -0.5));
}
// The same things while they are ink like the rest: plain tones for ink.hlsl to read. The stone keeps its blue there.
float3 StoneInk(float3 n, float3 paint) { return float3(1.0, 1.0, 1.0) * (0.10 + 0.55 * saturate(dot(n, float3(-0.62, 0.30, 0.72))) + 0.9 * (dot(paint, float3(0.3, 0.6, 0.1)) - 0.12)); }
float3 GemInk(float3 n) { return float3(0.05, 0.15, 0.92) * (0.28 + 0.72 * saturate(dot(n, float3(-0.62, 0.30, 0.72)))); }
