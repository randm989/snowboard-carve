// The far country in the ink pass: ridges standing in mist, a valley with a river, wet cloud and
// a bare sun. It is worked out from the direction alone, so it stays put however far the rider goes.
// Shared like ink.hlsl, which includes this text above itself. Every lookup goes a whole number of
// times round the horizon, so there is no seam.

// One range of hills. at: once round the horizon in 0..1, and the slope of the view (up is positive).
// base and tall: the crest's lowest slope and how far it rises above that. Returns ink, and how much
// of the pixel the range covers.
float2 Ridge(TEX, float2 at, float turns, float row, float base, float tall, float dark, float foot, float fringe)
{
	float big = NOISE(float2(at.x * turns, row)).r;
	float4 rough = NOISE(float2(at.x * turns * 5.0, row + 0.37));
	float crest = base + tall * (big * big * lerp(big, 1.0, 0.3) * 1.1 + 0.30 * (0.5 - abs(rough.r - 0.5)));
	// A fringe of firs: spikes of uneven height, thinning out in places.
	float spike = abs(frac(at.x * 620.0 + rough.b * 0.6) - 0.5) * 2.0;
	crest += fringe * (1.0 - spike) * saturate(rough.b * 2.2 - 0.5) * saturate(big * 3.0 - 0.6);

	float under = crest - at.y;
	// Dry strokes run down off the crest, leaning one way and then the other.
	float stroke = NOISE(float2(at.x * 11.0 + 4.0 * (big - 0.5) * at.y, at.y * 1.3 + row)).g;
	float body = exp(-max(under, 0.0) / foot);
	float ink = dark * body * (0.22 + 0.75 * smoothstep(0.55, 0.95, stroke) * smoothstep(0.35, 0.75, rough.g) * smoothstep(0.25, 0.7, big) + 0.30 * smoothstep(0.55, 0.9, rough.r));
	ink += dark * 0.6 * smoothstep(0.0045, 0.0, under) * smoothstep(0.30, 0.65, rough.r); // the brush line, broken
	return float2(saturate(ink), smoothstep(-0.0012, 0.0012, under));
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
// Returns ink from 0 to 1, and how much open sky is left here in front of the ranges.
float2 SkyInk(TEX, float3 dir, float3 toSun, float mist, float wash, float seconds)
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
	float2 r = Ridge(TEXARGS, at, 1.0, 0.13, -0.035, 0.160, 0.40 * clear * glare, 0.045, 0.0);
	ink = lerp(ink, r.x, r.y * saturate(clear * 2.0));
	open *= 1.0 - r.y * saturate(clear * 2.0);
	r = Ridge(TEXARGS, at, 2.0, 0.43, -0.075, 0.095, 0.55 * clear * glare, 0.026, 0.0);
	ink = lerp(ink, r.x, r.y * saturate(clear * 3.0));
	open *= 1.0 - r.y * saturate(clear * 3.0);
	r = Ridge(TEXARGS, at, 2.0, 0.71, -0.110, 0.060, 0.62 * lerp(clear, 1.0, 0.15) * glare, 0.018, 0.004);
	ink = lerp(ink, r.x, r.y);
	open *= 1.0 - r.y;

	// The valley floor: bare, with a river wandering across it and mist lying in it.
	float river = -0.150 + 0.022 * sin(at.x * 6.2831853 * 5.0) + 0.05 * (NOISE(float2(at.x * 3.0, 0.9)).r - 0.5);
	float bank = abs(at.y - river);
	ink = max(ink, 0.26 * clear * smoothstep(0.0035, 0.0015, bank) * smoothstep(0.35, 0.6, wet));
	r = Ridge(TEXARGS, at, 3.0, 0.23, -0.170, 0.050, 0.75 * lerp(clear, 1.0, 0.25), 0.028, 0.008);
	return float2(lerp(ink, r.x, r.y), open * (1.0 - r.y));
}
