// The snow of a groomed run: the corduroy that the snowcats leave, and the light of their lamps. Shared like snow.hlsl; the
// caller defines TEX, WASH(uv) and TRACK(uv). The cats themselves, and where they have been, are in BoardSim/core/Groomer.h.

// What SnowValue gives, made into corduroy. bed: metres from the run's middle, the same against half its width, how far down
// its stretch, and how much of a groomed run it is, as Groomer::Bed. evening: how far the cats have got, and how fresh
// the snow is that they have not come to. away: metres from the rider.
float Corduroy(TEX, float value, float2 xy, float4 bed, float2 evening, float away)
{
	float wide = fwidth(bed.x); // of a pixel, m. Outside the if, where every pixel has it
	float mask = smoothstep(0.55, 0.95, bed.w);
	if (mask <= 0.0) { return value; }
	float lane = clamp(floor((bed.y + 1.0) * 1.5), 0.0, 2.0);
	float behind = lane < 0.5 ? 26.0 : lane < 1.5 ? 0.0 : 13.0;
	float passed = step(0.0001, evening.x) * step((1.0 - bed.z) * 1450.0 + behind, evening.x * 1476.0);
	float fresh = mask * lerp(evening.y, 1.0, passed);
	// Whatever has gone over it since has broken it.
	float whole = 1.0 - smoothstep(0.02, 0.2, away < 19.0 ? TRACK(xy / 40.96).y : 0.0);
	fresh *= whole;

	float worn = WASH(xy * 0.031 + 0.7).r, dry = WASH(float2(bed.x * 0.9, xy.x * 0.045)).g;
	float patchy = lerp(smoothstep(0.75, 0.35, worn + 0.25 * (1.0 - fresh)), 1.0, fresh * fresh); // by the afternoon only patches are left
	value += (0.8 - value) * 0.65 * fresh; // combed snow is clean and pale
	// The ridges: a hand wide, so that they can be drawn at all, in strokes that dry out here and there.
	float at = bed.x / 0.17, ridge = abs(frac(at) - 0.5) * 2.0;
	float seen = 1.0 - smoothstep(0.25, 0.60, wide / 0.17);
	value -= 0.25 * fresh * patchy * seen * smoothstep(0.35, 0.95, ridge) * (0.55 + 0.45 * dry);
	// Further off they run together into broader strokes down the run.
	float broad = WASH(float2(bed.x * 0.75, xy.x * 0.006) + 0.2).g;
	value -= 0.17 * fresh * patchy * (1.0 - seen) * smoothstep(0.45, 0.75, broad) * (1.0 - smoothstep(0.25, 0.8, wide));
	// Where two cats' work meets, a low seam of snow is left.
	float seam = min(abs(bed.y + 1.0 / 3.0), abs(bed.y - 1.0 / 3.0)) * abs(bed.x) / max(abs(bed.y), 0.01);
	value -= 0.20 * fresh * (1.0 - smoothstep(0.05 + 0.4 * wide, 0.16 + 1.2 * wide, seam)) * (1.0 - smoothstep(0.3, 1.2, wide)) * (0.5 + 0.5 * dry);
	return value;
}

// How much of a cat's light falls on a spot, 0 to 1. lamp: where it stands, then the way it drives, as long as the light is strong.
float Lamplight(float2 xy, float4 lamp)
{
	float bright = length(lamp.zw);
	if (bright < 0.01) { return 0.0; }
	float2 way = lamp.zw / bright, off = xy - lamp.xy;
	float ahead = dot(off, way), aside = abs(dot(off, float2(-way.y, way.x)));
	float front = smoothstep(2.0, 5.0, ahead) * smoothstep(27.0, 7.0, ahead) * smoothstep(1.0, 0.35, aside / (2.4 + 0.42 * max(ahead, 0.0)));
	float back = 0.55 * smoothstep(-3.0, -5.0, ahead) * smoothstep(-13.0, -5.0, ahead) * smoothstep(1.0, 0.3, aside / (2.6 - 0.25 * min(ahead, 0.0)));
	return bright * max(front, back);
}

// The colour of snow in that light, by which ink.hlsl knows it.
float3 LampTint(float lamp) { return lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.96, 0.70), lamp); }
