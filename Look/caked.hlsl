// Snow stuck to the rider where they lay in it. The browser page and Unreal compile this same text; each adds up
// CakedAt over the patches of BoardSim/core/Caked.h with max, then asks CakedShows. at: a place on the rest pose, in metres.

float CakedLuck(float3 cell) { return frac(sin(dot(cell, float3(12.99, 78.23, 37.72))) * 4375.85); }

float CakedLumps(float3 at)
{
	float3 cell = floor(at), part = at - cell;
	part = part * part * (3.0 - 2.0 * part);
	float2 o = float2(0.0, 1.0);
	float4 low = float4(CakedLuck(cell), CakedLuck(cell + o.yxx), CakedLuck(cell + o.xyx), CakedLuck(cell + o.yyx));
	float4 high = float4(CakedLuck(cell + o.xxy), CakedLuck(cell + o.yxy), CakedLuck(cell + o.xyy), CakedLuck(cell + o.yyy));
	float4 mid = lerp(low, high, part.z);
	float2 row = lerp(mid.xz, mid.yw, part.x);
	return lerp(row.x, row.y, part.y);
}

// spot: its middle and reach. on: how much snow it holds, 0 to 1.
float CakedAt(float3 at, float4 spot, float on)
{
	return on * (1.0 - smoothstep(0.35, 1.25, distance(at, spot.xyz) / spot.w));
}

// How much of the cloth is hidden, 0 to 1. The less snow there is, the smaller the lumps that are left of it.
float CakedShows(float3 at, float thick)
{
	float lumps = 0.62 * CakedLumps(at * 26.0) + 0.38 * CakedLumps(at * 75.0 + 3.7);
	return smoothstep(0.0, 0.07, thick * 0.66 - lumps + 0.03) * step(0.001, thick);
}
