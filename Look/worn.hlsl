// Snow that many riders have packed: grey streaks along the hill, so that a worn line shows up
// between the trees. Shared like snow.hlsl; the caller defines TEX and WASH(uv).

// worn: how packed it is, 0 to 1. xy: metres. Returns how much ink to take from SnowValue, 0 to 1.
float WornInk(TEX, float worn, float2 xy)
{
	return worn * worn * (0.10 + 0.34 * WASH(float2(xy.y * 0.8, xy.x * 0.11)).g);
}
