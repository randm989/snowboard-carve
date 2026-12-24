// Snow that many riders have packed: grey streaks along the hill, so that a worn line shows up
// between the trees. Shared like snow.hlsl; the caller defines TEX and WASH(uv).

// worn: how packed it is, 0 to 1. xy: metres. tone: how light the snow is without it, shadow and all. Snow that is grey already
// takes little more, because the ink pass turns what gets much darker into ragged black blots. Returns how much ink to take from SnowValue, 0 to 1.
float WornInk(TEX, float worn, float2 xy, float tone)
{
	return worn * worn * (0.18 + 0.15 * WASH(float2(xy.y * 0.8, xy.x * 0.11)).g) * smoothstep(0.44, 0.72, tone);
}
