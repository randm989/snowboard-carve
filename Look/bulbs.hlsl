// Christmas lights on the trees: every bulb is a dab that faces the eye, laid on the picture before the ink
// pass, which keeps a strong colour as paint. Where they hang is in BoardSim/core/TreeLights.h.
// Shared like ink.hlsl.

// What the paint is. foot: where the tree
// stands. number: which bulb on it.
float3 BulbColour(float number, float2 foot)
{
	float tree = frac(sin(dot(floor(foot * 4.0), float2(12.9898, 78.233))) * 43758.5453);
	float pick = fmod(number + floor(tree * 40.0), 5.0);
	float3 gold = float3(1.0, 0.77, 0.03);
	if (tree < 0.35 || pick < 1.5) { return gold; } // some trees are all gold
	return pick < 2.5 ? float3(1.0, 0.10, 0.05) : pick < 3.5 ? float3(0.06, 0.85, 0.20) : float3(0.05, 0.42, 1.0);
}

// How far the glow has come out, 0 to 1: a little under a low sun, and all of it at night. wash and night are those of Daylight.h.
float BulbDusk(float wash, float night) { return max(night, 0.4 * smoothstep(0.25, 0.50, wash)); }

// How strong it is just now. They breathe, each in its own time, and none ever goes out.
float BulbGlow(float number, float2 foot, float seconds)
{
	return 0.80 + 0.20 * sin(seconds * (0.7 + 0.5 * frac(number * 0.618)) + number * 2.4 + foot.x);
}

// Half the width of the whole dab in metres, from how far off it is. Far ones are drawn larger than they are, so that
// they do not flicker, and shrink away before the trees they hang on are thinned out.
float BulbReach(float away, float dusk)
{
	return max(lerp(0.19, 0.27, dusk), away * 0.0037) * smoothstep(380.0, 220.0, away);
}

// At `from` the middle, which is 0, to the rim, which is 1: how much of its colour is laid on, and how much of what lies
// behind that covers. The dab itself is solid and no lighter than paper, or its edge would turn to white paint. The
// glow is thin, so it shows on dark branches and at night, and hardly on snow by day.
float2 BulbPaint(float from, float dusk)
{
	float rim = saturate(1.0 - from), solid = smoothstep(0.46, 0.32, from), glow = lerp(0.15, 0.85, dusk) * rim * rim;
	return float2(lerp(glow, 0.90, solid), lerp(0.5 * glow, 1.0, solid));
}
