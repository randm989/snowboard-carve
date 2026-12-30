// Christmas lights on the trees: every bulb is a dab that faces the eye, laid on the picture before the ink
// pass, which keeps a strong colour as paint. Where they hang is in BoardSim/core/TreeLights.h.
// Shared like ink.hlsl.

// What the paint is. foot: where the tree
// stands. number: which bulb on it.
float3 BulbColour(float number, float2 foot)
{
	if (number > 999.0) { return float3(0.10, 0.50, 1.0); } // a track that glows
	float tree = frac(sin(dot(floor(foot * 4.0), float2(12.9898, 78.233))) * 43758.5453);
	float pick = fmod(number + floor(tree * 40.0), 5.0);
	float3 gold = float3(1.0, 0.77, 0.03);
	if (tree < 0.35 || pick < 1.5) { return gold; } // some trees are all gold
	return pick < 2.5 ? float3(1.0, 0.10, 0.05) : pick < 3.5 ? float3(0.07, 1.00, 0.24) : float3(0.05, 0.42, 1.0);
}

// How far the glow has come out, 0 to 1: a little under a low sun, and all of it at night. wash and night are those of Daylight.h.
float BulbDusk(float wash, float night) { return max(night, 0.4 * smoothstep(0.25, 0.50, wash)); }

// How strong it is just now. They breathe, each in its own time, and none ever goes out.
float BulbGlow(float number, float2 foot, float seconds)
{
	return 0.92 + 0.08 * sin(seconds * (0.7 + 0.5 * frac(number * 0.618)) + number * 2.4 + foot.x);
}

// Half the width of the whole dab in metres, from how far off it is. Far ones are drawn larger than they are, so that
// they do not flicker, and shrink away before the trees they hang on are thinned out.
float BulbReach(float away, float dusk)
{
	return max(lerp(0.19, 0.23, dusk), away * 0.0037) * smoothstep(380.0, 220.0, away);
}

// The paint at `from` the middle, which is 0, to the rim, which is 1, and in the last number how much of what lies behind it
// covers. The bulb is stronger than any other colour, which is how ink.hlsl knows a light, but no lighter than paper, or its
// edge would turn to white paint. After dark a deeper ring of the same colour spreads round it, amber round gold. Its edge
// is quick, because gold that thins out over grey is what ink.hlsl takes for a snowcat's lamplight.
float4 BulbPaint(float3 colour, float from, float dusk)
{
	float bulb = smoothstep(0.42, 0.32, from), reach = 0.38 + 0.26 * dusk, ring = smoothstep(reach + 0.04, reach - 0.04, from);
	float3 deep = colour * float3(0.62, 0.38, 0.62);
	return float4(lerp(deep * ring * 0.9, colour * 1.05, bulb), max(bulb, 0.9 * ring));
}
