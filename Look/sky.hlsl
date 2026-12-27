// The far country in the ink pass: ridges standing in mist, a valley with a river, wet cloud and
// a bare sun. It is worked out from the direction alone, so it stays put however far the rider goes.
// Shared like ink.hlsl, which includes this text above itself. Every lookup goes a whole number of
// times round the horizon, so there is no seam.

// Great mountains with a lit and a shaded face. at, base and tall: at is once round the horizon in 0..1, and the slope of the view (up is positive);
// base and tall are the crest's lowest slope and how far it rises above that. count: how many stand round the horizon.
// sun: where it stands, once round the horizon in 0..1. fade: how far below the crest they are lost in mist.
float2 Peaks(TEX, float2 at, float count, float row, float base, float tall, float sun, float dark, float fade)
{
	float4 rough = NOISE(float2(at.x * 9.0, row + at.y * 0.35)), fine = NOISE(float2(at.x * 31.0, row + 0.21 + at.y * 1.1));
	float u = at.x * count, crest = -1.0, summit = 0.0, top = 0.0;
	for (int k = -1; k <= 1; ++k)
	{
		float i = floor(u) + float(k), turn = i - count * floor(i / count);
		float3 luck = frac(sin(float3(turn * 12.99, turn * 39.35, turn * 73.16) + row * 91.7) * 437.585);
		float x = i + 0.2 + 0.6 * luck.x, high = tall * (0.38 + 0.62 * luck.y * luck.y), away = abs(u - x);
		// Steep under the summit and long in the shoulders.
		float here = high * (1.0 - 0.72 * away / (0.55 + 0.35 * luck.z) + 0.16 * away * away);
		if (here > crest) { crest = here; summit = x; top = high; }
	}
	float ragged = (rough.r - 0.5) * 0.16 + (fine.r - 0.5) * 0.07;
	crest = base + max(crest, 0.18 * tall) + tall * ragged * smoothstep(0.0, 0.25, abs(u - summit) + 0.05);
	float under = crest - at.y, down = max(base + top - at.y, 0.0) / tall;

	// The ridge that comes down toward us from the summit parts the light from the shade. Smaller ribs do the same on each face.
	float spine = summit + (rough.g - 0.5) * 0.9 * down + 0.10 * sin(down * 17.0 + summit * 5.0) * saturate(down * 3.0);
	float across = (u - spine) * (frac(summit / count - sun) > 0.5 ? -1.0 : 1.0);
	float shade = smoothstep(-0.015, 0.03, across) * smoothstep(1.0, 0.35, across + down * 0.25);
	float ribs = NOISE(float2(at.x * count, row + 0.55 + down * 0.10)).g;
	float cut = NOISE(float2(at.x * 23.0 + (across > 0.0 ? 1.0 : -1.0) * down * 0.35, row + 0.7 + down * 0.22)).r;
	float ink = shade * (0.40 + 0.35 * smoothstep(0.42, 0.62, cut) + 0.25 * smoothstep(0.5, 0.8, ribs));
	ink += (1.0 - shade) * (0.05 + 0.50 * smoothstep(0.60, 0.70, cut)); // bare rock on the bright side
	ink *= exp(-max(under, 0.0) / fade);
	ink += 0.55 * smoothstep(0.0045, 0.0, under) * smoothstep(0.25, 0.55, fine.r);
	return float2(saturate(ink * dark), smoothstep(-0.0012, 0.0012, under));
}

// The valley far below: forest with clearings, a lake, and mist where the mountains rise. at: the bearing, once round in 0..1, and
// the slope of the view. way: the bearing as a direction. Returns ink, and how much of the pixel the floor covers.
float2 Valley(TEX, float2 at, float2 way, float fall, float turned, float clear)
{
	float edge = 0.012 + 0.018 * (NOISE(float2(at.x * 3.0, turned + 0.31)).r - 0.5);
	float under = edge - at.y;
	if (under <= 0.0) { return float2(0.0, 0.0); }
	// Where the look meets the floor, in heights of the eye above it.
	float away = 1.0 / (under + 0.018);
	float2 spot = way * away;
	spot += 0.9 * (NOISE(float2(at.x * 60.0, turned)).r - 0.5) * way; // tips along the far edge of every wood
	float woods = NOISE(spot * 0.021 + turned).r + 0.35 * (NOISE(spot * 0.09 + turned).r - 0.5);
	float forest = smoothstep(0.40, 0.50, woods);
	// The trees' tips: a fine upright grain that grows toward the eye.
	float grain = NOISE(float2(at.x * 40.0, turned + at.y * 9.0)).r;
	float ink = forest * (0.42 + 0.30 * smoothstep(0.35, 0.7, grain)) + 0.05;
	// A lake, long and dark, with bare ice along its shore and light lying across it.
	float2 lake = float2(frac(at.x - (turned > 0.5 ? 0.022 : -0.022) + 0.5) - 0.5, at.y + 0.40 * fall) / float2(0.050, 0.12 * fall + 0.004);
	float shore = 1.0 - length(lake) + 0.55 * (NOISE(float2(at.x * 9.0, turned + at.y * 3.0)).r - 0.5);
	float water = 0.26 + 0.14 * lake.y + 0.16 * smoothstep(0.55, 0.62, NOISE(float2(at.x * 4.0, at.y * 30.0)).r);
	ink = lerp(ink, 0.0, smoothstep(-0.30, -0.22, shore));
	ink = lerp(ink, water, smoothstep(0.0, 0.05, shore)) + 0.45 * smoothstep(0.06, 0.0, abs(shore - 0.03));
	ink *= clear * smoothstep(0.0, 0.055, under) * 0.85; // mist lies along the far side
	return float2(saturate(ink), smoothstep(0.0, 0.010, under));
}

// The mountain the run comes down. Uphill it fills the view up to its top, across the run it is level, and downhill it falls away
// below the valley. Returns ink, and how much of the pixel it covers.
float2 Mountainside(TEX, float2 at, float down, float fall, float turned, float clear)
{
	float up = smoothstep(0.05, -0.80, down);
	float top = frac(at.x + 0.05 * sin(turned * 40.0)) - 0.5; // one summit, a little to one side
	float big = NOISE(float2(at.x * 3.0, turned + 0.17)).r;
	float4 rough = NOISE(float2(at.x * 17.0, turned + 0.57));
	float crest = -down * fall * 1.05 - 0.02 + up * (0.10 + 0.20 * exp(-top * top * 60.0) + 0.05 * (big - 0.5)) + 0.006 * (rough.r - 0.5);
	float under = crest - at.y;
	if (under < -0.0012) { return float2(0.0, 0.0); }
	// Firs stand on it in woods with open snow between, thick low down and none near the top. Each is a dab in a cell of its
	// own, in three layers of different sizes laid over each other, so that no rows show.
	float high = smoothstep(0.11, 0.01, under) * up;
	float wood = NOISE(float2(at.x * 11.0, turned + under * 1.6)).r, edge = NOISE(float2(at.x * 47.0, turned + under * 7.0)).r;
	float thick = saturate(7.0 * (wood + 0.45 * (edge - 0.5) - 0.42)) * (1.0 - high);
	float dab = 0.0;
	for (int k = 0; k < 3; ++k)
	{
		float across = 430.0 + 170.0 * float(k);
		float2 cell = float2(at.x * across, under * (50.0 + 19.0 * float(k)));
		float column = floor(cell.x), turn = column - across * floor(column / across);
		cell.y += 7.0 * frac(sin(turn * 12.99 + float(k) * 5.1) * 437.585);
		float row = floor(cell.y);
		float3 luck = frac(sin(float3(turn * 12.99 + row * 78.23, turn * 39.35 + row * 11.14, turn * 73.16 + row * 52.24) + turned * 7.0 + float(k) * 3.7) * 437.585);
		float2 f = float2(cell.x - column, cell.y - row);
		float tall = 0.45 + 0.45 * luck.y, from = (1.0 - tall) * luck.z, wide = 0.34 * tall * saturate((f.y - from) / tall);
		float one = smoothstep(wide, wide - 0.14, abs(f.x - 0.32 - 0.36 * luck.z)) * step(from, f.y) * step(f.y, from + tall);
		dab = max(dab, one * step(luck.x, thick * 0.85) * (0.65 + 0.35 * luck.y));
	}
	// Rock shows near the top, in strokes that run down the slope.
	float rock = NOISE(float2(at.x * 24.0 + under * 0.7, turned + under * 1.3)).r;
	float ink = max(0.66 * dab, 0.13 * thick) + 0.20 * high * smoothstep(0.55, 0.66, rock) + 0.07 * smoothstep(0.35, 0.65, big);
	ink += 0.50 * smoothstep(0.0045, 0.0, under) * smoothstep(0.25, 0.55, rough.g);
	return float2(saturate(ink * lerp(0.25, 1.0, clear)), smoothstep(-0.0012, 0.0012, under));
}

// The sun's size in the sky, far larger than life. It grows as it sinks.
float SunSize(float3 toSun) { return lerp(0.062, 0.050, smoothstep(0.05, 0.14, toSun.z)); }

// The paint in the sky: a pale sun by day, an amber one when it is low, its glow after it has set, then a moon and stars.
// open: how much sky the ranges leave here. night: 0 by day, 1 in the dark. Returns a colour, and how thickly it lies.
float4 SunPaint(TEX, float3 dir, float3 toSun, float mist, float night, float open)
{
	float low = smoothstep(0.125, 0.075, toSun.z), away = length(dir - toSun), size = SunSize(toSun);
	float3 colour = lerp(float3(1.0, 0.975, 0.900), float3(1.0, 0.800, 0.460), low);
	float disc = smoothstep(size, size * 0.93, away) * open;
	float level = max(length(dir.xy), 0.05), up = dir.z / level;
	float side = 1.0 - dot(dir.xy, toSun.xy) / max(level * length(toSun.xy), 0.05); // 0 toward the sun, 2 with one's back to it
	// Light round the disc, and along the horizon when it is low. The far ranges stand in it and take half.
	float glow = 0.55 * exp(-away * 7.0) * (1.0 - 0.75 * night);
	glow = max(glow, low * (1.0 - 0.85 * night) * 0.62 * exp(-abs(up - 0.03) * 9.0) * exp(-side * 3.0));
	float thick = max(disc, glow * lerp(0.45, 1.0, open)) * saturate(1.35 * (1.0 - mist));

	if (night > 0.0)
	{
		// A crescent, up where the day's sun stood, and stars that are flecks of white.
		float3 moon = normalize(float3(1.0, -0.32, -0.06 + 0.23 * night));
		float crescent = smoothstep(0.036, 0.033, length(dir - moon)) * smoothstep(0.030, 0.034, length(dir - moon - float3(0.0, 0.015, 0.008)));
		float2 cell = float2(atan2(dir.y, dir.x) * 34.0, up * 34.0), at = floor(cell);
		float3 luck = frac(sin(float3(dot(at, float2(12.99, 78.23)), dot(at, float2(39.35, 11.14)), dot(at, float2(73.16, 52.24)))) * 4375.85);
		float star = step(0.72, luck.z) * smoothstep(0.075, 0.025, length(cell - at - 0.2 - 0.6 * luck.xy)) * smoothstep(0.45, 0.9, night);
		float shine = max(crescent * smoothstep(0.2, 0.5, night), star) * open;
		colour = lerp(colour, float3(0.97, 0.96, 0.93), shine);
		thick = max(thick, shine);
	}
	return float4(colour, thick);
}

// dir: the way the pixel looks. toSun: at the sun as it is painted. Both of length 1, x down the hill, y right, z up.
// mist hides the ranges from the far one forward, wash is how much ink the sky takes, both 0 to 1.
// turned: how far round the ranges are turned, 0 to 1, so that each run looks out on another part of them.
// fall: how steeply the run goes down, as height over length. All that is painted below eye level hangs on it.
// Returns ink from 0 to 1, and how much open sky is left here in front of the ranges.
float2 SkyInk(TEX, float3 dir, float3 toSun, float mist, float wash, float seconds, float turned, float fall)
{
	float level = max(length(dir.xy), 0.05);
	float2 at = float2(atan2(dir.y, dir.x) / 6.2831853, dir.z / level);

	// Cloud: two wet washes drifting apart, heavier high up, with bare paper left between.
	float2 cloud = float2(at.x * 2.0 + seconds * 0.0006, at.y * 0.55);
	float wet = NOISE(cloud).r * 0.65 + 0.35 * NOISE(float2(cloud.x * 2.0 - seconds * 0.0009, at.y * 1.7 + 0.4)).r;
	float ink = wash * (0.30 * smoothstep(0.46, 0.80, wet) * smoothstep(-0.05, 0.14, at.y) + 0.10 * smoothstep(0.1, 0.7, at.y));

	// The brush went round the sun: a broken line of ink, a thin wash outside it, and a pale halo. SunPaint fills it.
	float away = length(dir - toSun), size = SunSize(toSun);
	float halo = exp(-away * 5.0);
	float3 round_ = dir - toSun;
	float hand = NOISE(float2(atan2(round_.z, round_.x * toSun.y - round_.y * toSun.x) * 0.31831, 0.77)).r;
	float line_ = size * (1.04 + 0.10 * hand);
	ink *= 1.0 - 0.9 * halo;
	ink += (0.05 + 0.22 * wash) * (1.0 - mist) * smoothstep(size * 3.2, size, away) * (0.4 + 0.9 * wet);
	ink *= smoothstep(size * 0.92, size, away);
	ink += 0.55 * (1.0 - mist) * smoothstep(0.0045, 0.0015, abs(away - line_)) * smoothstep(0.30, 0.55, hand);
	float open = 1.0;

	// Ranges from far to near. Mist takes the far ones first.
	float clear = 1.0 - mist;
	float glare = 1.0 - 0.55 * halo;
	// Downhill the land opens: the valley floor lies far below, and the ranges stand up from its far side. They are lower
	// round the sun, which hangs over a pass. Uphill there is only the mountain this run comes down, so they end at its flanks.
	float down = dir.x / level, about = at.x, sun = atan2(toSun.y, toSun.x) / 6.2831853;
	float2 r;
	at.x += turned;
	if (down > -0.4)
	{
		float pass = frac(about - sun + 0.5) - 0.5, there = smoothstep(-0.40, 0.10, down);
		float high = there * lerp(0.62, 0.36, smoothstep(0.05, 0.90, down)) * (1.0 - 0.60 * exp(-pass * pass * 200.0));
		r = Peaks(TEXARGS, at, 10.0, 0.13, -0.03, high, sun + turned, 0.50 * clear * glare, 0.30);
		ink = lerp(ink, r.x, r.y * saturate(clear * 2.0));
		open *= 1.0 - r.y * saturate(clear * 2.0);
		r = Peaks(TEXARGS, at, 16.0, 0.43, -0.05, 0.62 * high, sun + turned, 0.80 * clear * glare, 0.17);
		ink = lerp(ink, r.x, r.y * saturate(clear * 3.0));
		open *= 1.0 - r.y * saturate(clear * 3.0);
		r = Valley(TEXARGS, float2(about, at.y), dir.xy / level, fall, turned, clear);
		ink = lerp(ink, r.x, r.y);
		open *= 1.0 - r.y;
	}
	r = Mountainside(TEXARGS, float2(about, at.y), down, fall, turned, clear);
	return float2(lerp(ink, r.x, r.y), open * (1.0 - r.y));
}
