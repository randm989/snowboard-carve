// How a tree changes with distance. It has three shapes, each simpler than the last, and every point of the finer
// ones knows where it lies on the next. So a tree far off draws its needles in until it is the simpler shape, and
// only then are the two swapped; close by they grow out again, like strokes added with a fine brush.
// The swaps are at these shares of the picture's height: 0.30 and 0.12, in make_look.py and rig/main.js.

// size: metres from the middle of the tree to its furthest point, below 0 on the second shape, 0 on the last.
// away: metres to the camera. zoom: the larger of the two scales in the projection.
// Returns 0 for the shape as it is, 1 for the next simpler one.
float DrawnIn(float size, float away, float zoom)
{
	float share = zoom * abs(size) / max(away, 0.1);
	return size > 0.0 ? smoothstep(0.72, 0.33, share) : size < 0.0 ? smoothstep(0.27, 0.13, share) : 0.0;
}

// A direction that was packed in two numbers.
float3 Unfolded(float2 p)
{
	float3 n = float3(p, 1.0 - abs(p.x) - abs(p.y));
	float under = max(-n.z, 0.0);
	n.x += n.x >= 0.0 ? -under : under;
	n.y += n.y >= 0.0 ? -under : under;
	return normalize(n);
}

// How well the brush holds ink at a spot on a tree, 0 to 1. A tree between the camera and the rider is painted with a dry
// one: whatever holds less than its share is left out. It comes as broken strokes along the branches that stay on the
// tree, so the tree keeps its size and outline. spot: metres from the foot, z up.
float Held(float3 spot)
{
	float across = length(spot.xy);
	float2 at = float2(atan2(spot.y, spot.x) * 13.0 + across * 1.5, spot.z * 9.0 - across * 2.0), cell = floor(at), f = smoothstep(0.0, 1.0, at - cell);
	float4 luck = frac(sin(float4(dot(cell, float2(12.9898, 78.233)), dot(cell + float2(1.0, 0.0), float2(12.9898, 78.233)), dot(cell + float2(0.0, 1.0), float2(12.9898, 78.233)), dot(cell + 1.0, float2(12.9898, 78.233)))) * 43758.5453);
	return lerp(lerp(luck.x, luck.y, f.x), lerp(luck.z, luck.w, f.x), f.y);
}
