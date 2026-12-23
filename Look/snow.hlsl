// How the snow is drawn, before Ink sees it. Shared like ink.hlsl; the caller defines TEX and
// WASH(uv) (the noise texture, filtered) and TRACK(uv) (the heights from Snow.h: metres, wear).

// xy: metres, x down the hill. up: the ground's own upward normal. centre: middle of the grid,
// metres. ice: how icy it is, 0 to 1. toSun: at the sun, of length 1.
// Returns how light the snow is: 0.8 is bare paper, 1 is white paint, less is ink.
float SnowValue(TEX, float2 xy, float3 up, float2 centre, float ice, float3 toSun)
{
	const float cell = 0.04, reach = 1024.0 * 0.04;
	// The grid follows the rider, so what it holds is only good near them.
	float2 off = abs(xy - centre) / (reach * 0.5);
	float inside = 1.0 - smoothstep(0.85, 0.97, max(off.x, off.y));
	float2 at = xy / reach;
	float e = cell / reach;
	float2 here = TRACK(at) * inside;
	float2 lean = float2(TRACK(at + float2(e, 0.0)).x - TRACK(at - float2(e, 0.0)).x, TRACK(at + float2(0.0, e)).x - TRACK(at - float2(0.0, e)).x) * inside / (2.0 * cell);

	float blot = WASH(xy * 0.23).r, grain = WASH(xy * 1.9).b;
	float value = 0.8;

	// Long dry strokes down the hill. They are the snow's texture and what shows the speed.
	float stroke = WASH(float2(xy.y * 0.21, xy.x * 0.035)).g * (0.62 + 0.38 * WASH(xy * 0.041).r);
	value -= 0.22 * smoothstep(0.68, 0.88, stroke);
	// Short wind ripples across the hill, in drifts. They go by under the board, so they show how fast it is.
	float ripple = WASH(float2(xy.x * 0.42 + 0.5 * sin(xy.y * 0.5), xy.y * 0.075)).g * (0.45 + 0.55 * WASH(xy * 0.027 + 0.3).r);
	value -= 0.17 * smoothstep(0.62, 0.80, ripple);
	// Steep banks take a wash, and so does ground that rises toward the rider, so that a
	// jump or a roller shows up from far away. A bank turned from the sun is dark enough already.
	float sunlit = saturate(dot(up, toSun) / toSun.z);
	float wash = (0.80 + 0.20 * blot) * lerp(0.1, 1.0, sunlit);
	value -= 0.17 * smoothstep(0.02, 0.16, 1.0 - up.z) * wash;
	value -= 0.34 * smoothstep(0.10, -0.06, up.x) * wash;

	// Ice is a scraped, darker sheen.
	value -= ice * (0.16 + 0.34 * WASH(float2(xy.y * 0.6, xy.x * 0.09)).g);

	// The track: ink settles in the cut and on slopes turned from the light, and turned-up
	// snow facing the light is white.
	float turned = dot(lean, normalize(toSun.xy));
	float cut = saturate(-here.x / 0.08); // a firm edge cuts about 6 cm
	float drag = WASH(float2(xy.y * 0.55, xy.x * 0.12) + 0.4).g; // bristles dragged through it
	value -= here.y * (0.04 + 0.08 * grain) + 0.13 * smoothstep(0.08, 0.35, cut) + cut * cut * (0.05 + 0.62 * drag * (0.5 + 0.5 * blot));
	value -= 0.65 * saturate(turned * 0.7);
	value += (0.30 * saturate(-turned * 1.1) + 1.6 * saturate(here.x)) * saturate(here.y * 1.5) * (1.0 - cut);
	return clamp(value, 0.06, 1.0);
}

// The standing shadows from ShadeMap.h. The caller defines SHADE(uv), 1 in full sun. frame: the map's
// corner in metres, then one over its size in metres.
float StandingLight(TEX, float2 xy, float4 frame)
{
	float2 at = (xy - frame.xy) * frame.zw;
	float2 off = abs(at - 0.5) * 2.0;
	return lerp(SHADE(at), 1.0, smoothstep(0.94, 1.0, max(off.x, off.y)));
}
