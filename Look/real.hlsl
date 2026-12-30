// The one thing in the game that isn't ink: a cut stone, what it stands on, and the light it throws. The browser page and
// Unreal compile this same text. Each defines TEX, NOISE(uv) and DEPTH(uv) first, as for ink.hlsl, which stays as it is:
// the picture is made into ink, and `Shine` goes over it. All places are metres on the simulation's axes.

#define GEM_RINGS 5
#define GEM_WIDE 0.055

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

float3 GemTurn(float a, float3 v) { return float3(v.x * cos(a) - v.y * sin(a), v.x * sin(a) + v.y * cos(a), v.z); }

// What the stone sees around it, by the world's axes, so that it slides over the faces as the stone or the eye moves. In the room: old boards,
// a window and the open door with the snow outside. outside: 1 under the sky, with snow below and dark trees all round.
float3 GemRoom(float3 d, float outside)
{
	float3 at = d * 5.5, cell = floor(at), from = frac(at) - 0.5;
	float luck = frac(sin(dot(cell, float3(12.99, 78.23, 37.72))) * 4375.85);
	if (outside > 0.5)
	{
		float turn = atan2(d.y, d.x), tops = 0.13 + 0.07 * sin(turn * 9.0) + 0.05 * sin(turn * 23.0 + 1.0);
		float3 open = d.z > 0.0 ? lerp(float3(0.75, 0.86, 1.05), float3(0.22, 0.36, 0.70), saturate(d.z * 1.3)) : lerp(float3(0.80, 0.86, 0.98), float3(0.42, 0.48, 0.60), saturate(-d.z * 1.4));
		float trees = smoothstep(tops + 0.02, tops - 0.02, d.z) * smoothstep(-0.10, -0.06, d.z);
		float sun = smoothstep(0.965, 0.985, dot(d, normalize(float3(-0.45, 0.45, 0.65))));
		return lerp(open, float3(0.020, 0.028, 0.030), trees) + float3(1.0, 0.95, 0.85) * 9.0 * sun;
	}
	float window = smoothstep(0.30, 0.22, abs(d.x - 0.1)) * smoothstep(0.30, 0.22, abs(d.z - 0.22)) * step(0.0, d.y) * step(0.03, abs(d.x - 0.1)) * step(0.03, abs(d.z - 0.22));
	float door = smoothstep(0.32, 0.22, abs(d.y + 0.15)) * smoothstep(0.75, 0.55, abs(d.z)) * step(0.0, -d.x);
	float beams = 0.5 + 0.5 * sin(d.z * 26.0);
	float3 wood = float3(0.055, 0.045, 0.040) * (0.5 + beams * 0.7) + float3(0.02, 0.025, 0.035) * saturate(d.z + 0.4);
	// Glints of its own light on whatever is about, which is what makes a cut stone flash as it turns.
	float glints = step(0.70, luck) * smoothstep(0.36, 0.10, length(from)) * (0.6 + 2.6 * frac(luck * 37.0));
	return wood + float3(0.95, 1.05, 1.20) * (3.4 * window + 2.2 * door + 1.1 * glints);
}

// The lights that move about in it.
float GemSoul(float3 p, float3 d, float reach, int i, float seconds)
{
	float k = float(i) * 2.399, t = seconds * (0.23 + 0.05 * float(i));
	float3 at = float3(0.50 * sin(t + k), 0.50 * cos(t * 0.8 + k * 1.7), 0.10 + 0.26 * sin(t * 0.6 + k * 2.3) - 0.12);
	float along = clamp(dot(at - p, d), 0.0, reach);
	float3 off = p + d * along - at;
	return 1.6 * exp(-dot(off, off) * 700.0) + 0.14 * exp(-dot(off, off) * 60.0);
}

// p: on the stone, from its middle. n: the face. d: the way the eye looks. All by the world's axes, in which the stone is `turned`.
float3 GemColour(float3 p, float3 n, float3 d, float glow, float seconds, float turned, float outside)
{
	p = GemTurn(-turned, p) / GEM_WIDE; n = GemTurn(-turned, n); d = GemTurn(-turned, d);
	// Where two faces meet, the edge is ground off a little. It catches light of its own, which is what tells the eye that this is solid.
	float edge = 0.0;
	float3 over = n, up = float3(0.0, 0.0, 1.0);
	if (n.z < 0.99) { float t = smoothstep(0.011, 0.002, (0.46 - p.z) / max(sqrt(1.0 - n.z * n.z), 0.1)); if (t > edge) { edge = t; over = up; } }
	for (int ring = 0; ring < GEM_RINGS; ring++)
	{
		for (int i = 0; i < 8; i++)
		{
			float4 f = GemFace(ring, i);
			float same = dot(f.xyz, n);
			if (same < 0.995)
			{
				float t = smoothstep(0.011, 0.002, (f.w - dot(f.xyz, p)) / max(sqrt(1.0 - same * same), 0.1));
				if (t > edge) { edge = t; over = f.xyz; }
			}
		}
	}
	float3 ground = normalize(n + over);
	float3 key = GemTurn(-turned, outside > 0.5 ? normalize(float3(-0.45, 0.45, 0.65)) : normalize(float3(-0.75, 0.35, 0.55)));
	float bare = pow(1.0 - saturate(-dot(d, n)), 5.0);
	float mirror = 0.06 + 0.94 * bare;
	float3 through = float3(0.0, 0.0, 0.0);
	for (int c = 0; c < 3; c++) // red bends least and blue most: that is all the rainbow there is
	{
		float bends = c == 0 ? 1.56 : c == 1 ? 1.61 : 1.68;
		float thick = c == 0 ? 2.40 : c == 1 ? 1.15 : 0.16; // how much of each the stone keeps
		float shines = c == 0 ? 0.03 : c == 1 ? 0.20 : 0.95;
		float3 at = p, way = refract(d, n, 1.0 / bends);
		float left = 1.0, sum = 0.0;
		for (int hop = 0; hop < 5; hop++)
		{
			float3 face;
			float run = GemLeaves(at, way, face);
			float soul = 0.0;
			if (hop < 2) { for (int i = 0; i < 6; i++) { soul += GemSoul(at, way, run, i, seconds); } }
			sum += left * glow * (shines * 0.060 * run + soul * (0.50 + shines * 0.8) * (hop == 0 ? 1.3 : 0.6));
			left *= exp(-thick * run);
			at += way * run;
			float3 leaves = refract(way, -face, bends);
			if (dot(leaves, leaves) > 0.01)
			{
				float back = 0.05 + 0.95 * pow(1.0 - saturate(dot(leaves, face)), 5.0);
				float3 seen = GemRoom(GemTurn(turned, leaves), outside);
				sum += left * (1.0 - back) * (c == 0 ? seen.r : c == 1 ? seen.g : seen.b);
				left *= back;
			}
			way = reflect(way, -face);
			if (left < 0.02) { break; }
		}
		if (c == 0) { through.r = sum; } else if (c == 1) { through.g = sum; } else { through.b = sum; }
	}
	// The side away from the light is darker, inside and out, as on anything round.
	float side = 0.30 + 1.25 * pow(saturate(dot(n, key) * 0.55 + 0.45), 1.6);
	float3 result = through * side * (1.0 - mirror) + GemRoom(GemTurn(turned, reflect(d, n)), outside) * mirror * 0.75;
	float catches = 0.10 + 0.9 * saturate(dot(ground, key)) + 4.0 * pow(saturate(dot(reflect(d, ground), key)), 12.0);
	return lerp(result, float3(0.42, 0.58, 0.95) * catches * (0.35 + 0.35 * outside + 0.4 * glow), edge * 0.55);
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
	body *= smoothstep(0.15, 0.40, length(a)); // whoever has it on them is lit up by it, and it gets out all round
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

// Four numbers of chance for a square of the ground, the same each time.
float4 GemLuck(float2 cell)
{
	cell -= 1024.0 * floor(cell / 1024.0);
	float4 q = frac(float4(cell.x, cell.y, cell.x, cell.y) * float4(0.1031, 0.1030, 0.0973, 0.1099));
	q += dot(q, q.wzxy + 33.33);
	return frac((q.xxyz + q.yzzw) * q.zywx);
}

// Perlin's noise, about -0.7 to 0.7: smooth, and with no grain, unlike noise.png.
float Perlin(float2 at)
{
	float2 cell = floor(at), f = at - cell, k = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	float2 a = GemLuck(cell).xy * 2.0 - 1.0, b = GemLuck(cell + float2(1.0, 0.0)).xy * 2.0 - 1.0, c = GemLuck(cell + float2(0.0, 1.0)).xy * 2.0 - 1.0, d = GemLuck(cell + float2(1.0, 1.0)).xy * 2.0 - 1.0;
	return lerp(lerp(dot(a, f), dot(b, f - float2(1.0, 0.0)), k.x), lerp(dot(c, f - float2(0.0, 1.0)), dot(d, f - float2(1.0, 1.0)), k.x), k.y);
}

// Its light on snow by day. The pattern lies on the hill, so it runs through under whoever carries the stone, and it is never still:
// a veil that drifts, bright threads that cross and part in it, waves that go outward, and grains of snow that catch it.
// snow: the paper there. p: from the stone, at: the place on the hill, both m. power: how much gets there. grain: m that ten points of the picture cover there.
float3 GemOnSnow(float3 snow, float3 p, float2 at, float power, float seconds, float grain, float3 dir)
{
	float r = length(p), t = seconds;
	float2 way = p.xy / max(length(p.xy), 0.05);
	// How far it gets differs all round and changes, as with a flame.
	float2 warp = float2(Perlin(at * 0.8 + float2(0.0, t * 0.31)), Perlin(at * 0.8 + float2(7.3 - t * 0.27, 3.1)));
	float veil = Perlin(at * 1.15 + warp * 1.5 + float2(t * 0.35, -t * 0.22)) + 0.5 * Perlin(at * 2.6 - warp * 1.2 + float2(-t * 0.42, t * 0.37));
	float tongues = Perlin(way * 2.3 + float2(r * 0.55 - t * 0.95, r * 0.35 - t * 0.50));
	float far_ = max(r - 0.95, 0.0) * (1.0 - 0.75 * tongues - 0.55 * veil);
	float fall = power * exp(-far_ * far_ * 0.10 - far_ * 0.62) * smoothstep(7.0, 4.5, r);
	float wave = 0.5 + 0.5 * sin(r * 3.4 - t * 3.1 + 2.5 * veil);
	// Threads, where two noises are both near nothing or either is.
	float a = abs(Perlin(at * 1.9 + warp * 2.1 + float2(t * 0.33, t * 0.21))), b = abs(Perlin(at * 2.7 - warp * 1.7 + float2(-t * 0.29, t * 0.44)));
	float thread = 0.6 * pow(saturate(1.0 - 11.0 * a), 2.0) + 0.4 * pow(saturate(1.0 - 13.0 * b), 2.0) + 1.3 * saturate(1.0 - 6.0 * (a + b));
	thread *= smoothstep(-0.25, 0.45, veil + 0.5 * warp.x); // here and there, not a net
	float amount = 1.0 - exp(-fall * (0.70 + 0.9 * veil + 0.30 * wave));
	float3 blue = lerp(float3(0.10, 0.34, 0.95), float3(0.36, 0.30, 0.98), saturate(0.45 + 1.3 * warp.x + 0.25 * sin(t * 0.7 + r)));
	blue = lerp(blue, float3(0.22, 0.70, 1.0), saturate(0.3 + 1.2 * warp.y));
	float3 result = lerp(snow, blue, 0.84 * amount);
	result = lerp(result, float3(0.70, 0.95, 1.0), saturate(thread * fall * (0.35 + 0.5 * wave)) * 0.75);
	// Grains. Their squares keep about the same size in the picture, so none is too small to be seen.
	for (int i = 0; i < 2; i++)
	{
		float size = max(grain, 0.02) * (i == 0 ? 1.1 : 2.6);
		size = exp2(ceil(log2(size)));
		float2 cell = floor(at / size);
		float4 luck = GemLuck(cell + float(i) * 17.0);
		float2 off = at / size - cell - 0.5 - 0.5 * (luck.xy - 0.5);
		// Each has its own beat, and flashes when the eye passes the way it looks.
		float flash = pow(0.5 + 0.5 * sin(t * (2.0 + 4.5 * luck.z) + 6.2831853 * luck.w + 30.0 * dot(dir, luck.zwx - 0.5)), i == 0 ? 7.0 : 16.0);
		float star = i == 0 ? smoothstep(0.24, 0.05, length(off)) : saturate(1.0 - 9.0 * sqrt(abs(off.x * off.y)) - 2.2 * length(off)) + smoothstep(0.13, 0.04, length(off));
		result = lerp(result, float3(0.97, 1.0, 1.0), saturate(star * flash * step(i == 0 ? 0.35 : 0.5, luck.y) * saturate(fall * 3.0)));
	}
	return result;
}

// Motes that rise round whoever carries it, on three sheets that face the eye. near_: how far off the picture is there, along `ahead`.
float3 GemMotes(float3 result, float3 view, float3 across, float4 gem, float3 eye, float near_, float3 ahead, float seconds)
{
	float3 side = normalize(across);
	float middle = dot(gem.xyz, ahead) / dot(ahead, ahead);
	for (int i = 0; i < 3; i++)
	{
		float away = middle + 0.75 * (float(i) - 1.0);
		if (away < 0.5 || away > near_) { continue; }
		float3 q = view * away, off = q - gem.xyz;
		float strength = gem.w * exp(-dot(off, off) * 0.55);
		if (strength < 0.02) { continue; }
		float2 at = float2(dot(q + eye, side), q.z + eye.z - seconds * (0.34 + 0.13 * float(i))) / 0.21 + float(i) * 31.7;
		at.x += 0.35 * sin(at.y * 1.1 + seconds * 0.8);
		float2 cell = floor(at);
		float4 luck = GemLuck(cell);
		float2 from = at - cell - 0.5 - 0.6 * (luck.xy - 0.5);
		float size = (0.05 + 0.07 * luck.z) * saturate(0.25 + away * 0.2), // no big blobs in front of a close camera
			d = length(from) / size, beat = 0.55 + 0.45 * sin(seconds * (3.0 + 5.0 * luck.z) + luck.w * 6.2831853);
		float there = step(0.62, luck.w) * saturate(strength * 1.6) * beat;
		result = lerp(result, float3(0.16, 0.50, 1.0), there * 0.75 * exp(-d * d * 0.55));
		result = lerp(result, float3(0.85, 0.98, 1.0), there * smoothstep(0.75, 0.3, d));
	}
	return result;
}

// Over the finished ink. picture: what was drawn there, light of any strength where it is real, and k: how much it is that.
// gem: from the eye, and how strongly it shines. dim: how much darker the room is than the snow outside, 0 to 1, or 0 for a picture from outside.
// solid: 1 where the stone itself can be seen, so that it darkens what it rests on.
// eye: where the picture is seen from, on the hill.
// way: which way the cabin's front looks, or 0 where there is none round it and the light goes everywhere.
float3 Shine(TEX, float2 uv, float2 pixel, float3 inked, float3 picture, float k, float3 dir, float3 ahead, float3 across, float3 upward, float4 gem, float dim, float2 way, float solid, float seconds,
	float4 a, float4 b, float4 c, float4 d, float4 e, float4 f, float3 eye)
{
	float3 result = inked;
	if (gem.w > 0.0 || dim > 0.0)
	{
		float depth = DEPTH(uv), slant = max(dot(dir, ahead), 0.2);
		float3 view = ahead + (uv.x * 2.0 - 1.0) * across + (uv.y * 2.0 - 1.0) * upward, p = view * depth;
		float3 px = across * (2.0 * pixel.x), py = upward * (2.0 * pixel.y);
		float3 light = float3(0.0, 0.0, 0.0);
		float falls = 0.0;
		if (gem.w > 0.0 && depth < 40.0)
		{
			// Which way the surface looks, from its neighbours, on the side where nothing juts out.
			float3 r = (view + px) * DEPTH(uv + float2(pixel.x, 0.0)) - p, l = p - (view - px) * DEPTH(uv - float2(pixel.x, 0.0));
			float3 u = (view + py) * DEPTH(uv + float2(0.0, pixel.y)) - p, o = p - (view - py) * DEPTH(uv - float2(0.0, pixel.y));
			float3 n = normalize(cross(dot(r, r) < dot(l, l) ? r : l, dot(u, u) < dot(o, o) ? u : o) + float3(0.0, 0.0, 0.000001));
			n = dot(n, dir) > 0.0 ? -n : n;
			float open = Blocked(gem.xyz, p, a) * Blocked(gem.xyz, p, b) * Blocked(gem.xyz, p, c) * Blocked(gem.xyz, p, d) * Blocked(gem.xyz, p, e) * Blocked(gem.xyz, p, f);
			light = GemLight(TEXARGS, p - gem.xyz, n, gem.w, seconds) * open;
			falls = gem.w * open * smoothstep(-0.1, 0.45, dot(n, normalize(gem.xyz - p)));
			if (dim <= 0.0 && dot(way, way) > 0.5)
			{
				float2 spill = Spill(p - gem.xyz, way);
				falls *= spill.x * 1.6;
				light = light * spill.x * 5.0 + float3(0.25, 0.62, 1.6) * spill.y * gem.w * 1.6;
			}
		}
		// By day only what is as pale as snow turns blue. Clothes and faces get a sheen and keep their colour: the scarf says who it is.
		float least = min(result.r, min(result.g, result.b)), most = max(result.r, max(result.g, result.b));
		float pale = dim > 0.0 ? 1.0 : smoothstep(0.34, 0.5, least) * smoothstep(0.55, 0.4, 1.0 - least / max(most, 0.001));
		light *= lerp(0.4, 1.0, pale);
		float3 bare = saturate(result);
		// Paint that light falls on, and a little that hangs in the air of the room.
		float3 paint = result * (1.0 - dim) + (result * 0.86 + 0.05) * light;
		float lit = saturate(gem.w * 3.0);
		result = dim > 0.0 ? lerp(result * (1.0 - dim), 1.0 - exp(-1.25 * paint), lit) : 1.0 - (1.0 - saturate(result)) * exp(-1.25 * (result * 0.86 + 0.12) * light);
		// Snow is near white already, so blue on it has to take the other colours away.
		if (dim <= 0.0)
		{
			result *= 1.0 - float3(0.55, 0.22, 0.0) * saturate(light.b) * pale;
			if (falls * pale > 0.0 && dot(p - gem.xyz, p - gem.xyz) < 49.0) { result = lerp(result, GemOnSnow(bare, p - gem.xyz, p.xy + eye.xy, falls, seconds, 20.0 * pixel.y * length(upward) * depth, dir), pale); }
			if (gem.w > 0.0 && dot(way, way) < 0.5) { result = GemMotes(result, view, across, gem, eye, depth, ahead, seconds); }
		}
	}
	if (solid > 0.0)
	{
		// What it lies in gets less of the day.
		float3 p = (ahead + (uv.x * 2.0 - 1.0) * across + (uv.y * 2.0 - 1.0) * upward) * DEPTH(uv) - gem.xyz;
		float near_ = max(length(p) - GEM_WIDE * 0.7, 0.0) / GEM_WIDE;
		result *= 1.0 - 0.6 * (1.0 - 0.6 * gem.w) * exp(-near_ * near_ * 2.2);
	}
	result = lerp(result, Filmed(picture), k);
	if (gem.w > 0.0 && solid > 0.0)
	{
		// The glare round the stone itself.
		float away = DEPTH(uv) / max(dot(dir, ahead), 0.2), along = dot(gem.xyz, dir), far_ = length(gem.xyz);
		float3 off = gem.xyz - dir * along;
		float wide = dot(off, off), seen = smoothstep(-0.05, 0.0, away - along) * step(0.0, along);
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
// What it stands on while that is ink like the rest: plain tones for ink.hlsl to read.
float3 StoneInk(float3 n, float3 paint) { return float3(1.0, 1.0, 1.0) * (0.10 + 0.55 * saturate(dot(n, float3(-0.62, 0.30, 0.72))) + 0.9 * (dot(paint, float3(0.3, 0.6, 0.1)) - 0.12)); }
