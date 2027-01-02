// A puff of atomized snow, as it comes off a board in the air: soft, see-through and grainy, with no edge of its own. Many of them make
// one cloud. Only for what runs for each pixel; spray.hlsl says how large a puff is, and how much of it is left.
bool IsPowder(float tone) { return abs(tone - 0.985) < 0.005; }
float PuffDust(float2 p) { p = frac(p * float2(0.1031, 0.1130)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x * 7.13); }
float PuffCloud(float2 p)
{
	float2 i = floor(p), f = frac(p);
	f = f * f * (3.0 - 2.0 * f);
	return lerp(lerp(PuffDust(i), PuffDust(i + float2(1.0, 0.0)), f.x), lerp(PuffDust(i + float2(0.0, 1.0)), PuffDust(i + float2(1.0, 1.0)), f.x), f.y);
}
// at: where on splats.png this would be, so each of the sixteen marks gives a puff of its own. left: from Clump.
float PowderPaint(float2 at, float left)
{
	float2 q = frac(at * 4.0) * 2.0 - 1.0, seed = floor(at * 4.0) * 17.0;
	float body = saturate(1.0 - dot(q, q));
	float wisp = PuffCloud(q * 2.6 + seed + 40.0);
	float thick = left * body * sqrt(body) * (0.05 + 2.8 * wisp * wisp * (0.3 + 1.2 * PuffCloud(q * 7.0 + seed + 90.0)));
	// The grains show where it is thin, like a dry brush on paper.
	float2 spot = (q + 1.5) * 24.0 + seed;
	float grain = step(1.0 - 0.45 * thick, PuffDust(floor(spot))) * smoothstep(0.5, 0.25, length(frac(spot) - 0.5));
	return saturate(1.05 * thick + 0.5 * grain * saturate(4.0 * thick));
}
