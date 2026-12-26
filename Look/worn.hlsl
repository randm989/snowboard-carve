// Snow that many riders have packed: grey streaks along the hill, so that a worn line shows up
// between the trees. Shared like snow.hlsl; the caller defines TEX and WASH(uv).

// worn: how packed it is, 0 to 1. xy: metres. tone: how light the snow is without it, shadow and all. Snow that is grey already
// takes little more, because the ink pass turns what gets much darker into ragged black blots. Returns how much ink to take from SnowValue, up to 1; below 0 it is white paint.
float WornInk(TEX, float worn, float2 xy, float tone)
{
	float streaks = worn * worn * (0.18 + 0.15 * WASH(float2(xy.y * 0.8, xy.x * 0.11)).g);
	// Where the packed snow ends, the untouched snow stands above it: a ragged dark stroke for the cut edge, and a light rim on
	// the powder over it. The line is found between the trees by them. Combed runs lie between the two and get neither.
	float at = worn + 0.24 * (WASH(xy * 0.31).b - 0.5);
	float edge = 0.42 * smoothstep(0.42, 0.56, at) * smoothstep(0.90, 0.74, at);
	float rim = 0.22 * smoothstep(0.02, 0.10, at) * smoothstep(0.32, 0.22, at);
	// Both together stop short of what the ink pass turns black, which in the shade of a tree is soon reached.
	return min(streaks * smoothstep(0.44, 0.72, tone) + edge, max(0.0, 1.0 - 0.47 / max(0.1, tone))) - rim;
}
