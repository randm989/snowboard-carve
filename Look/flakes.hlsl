// Falling snow, worked out from a number, the eye and the time alone, so nothing has to be moved or
// sent. The flakes fill a box that goes with the eye; one that leaves by a side comes back at the other.
// Shared like ink.hlsl.

float3 FlakeSeed(float id) { return frac(sin(float3(id, id + 0.37, id + 0.71) * float3(12.9898, 78.233, 37.719)) * 43758.5453); }

// Metres from the eye. x down the hill, y right, z up.
float3 FlakeFrom(float id, float3 eye, float seconds)
{
	const float3 box = float3(26.0, 26.0, 16.0);
	float3 seed = FlakeSeed(id);
	float3 fall = float3(-0.5, 0.9, -1.1 - 0.5 * seed.x);
	float3 sway = 0.25 * sin(seconds * (0.7 + seed.yzx) + seed.zxy * 6.28);
	return (frac(seed + (fall * seconds + sway - eye) / box) - 0.5) * box;
}

// How it moves past the eye, for its streak: metres a second. pace: how fast time runs for it, 1 as ever, and below 0 it rises. `seconds` above is
// what that has added up to, so a flake that hangs still is where it stopped.
float3 FlakeDrift(float id, float3 eyeSpeed, float pace) { return float3(-0.5, 0.9, -1.1 - 0.5 * FlakeSeed(id).x) * pace - eyeSpeed; }

// share: this flake's number over how many there are. Returns width in metres, how much longer than
// wide, paint (as in ink.hlsl), and opacity. Those that rise are larger and most of them ink, or nobody sees it on pale snow.
float4 FlakeLook(float id, float share, float snowfall, float speed, float away, float pace)
{
	float3 seed = FlakeSeed(id + 0.5);
	float back = saturate(-pace * 1.5);
	float wide = (0.026 + 0.050 * seed.x * seed.x) * (1.0 + 0.7 * back);
	float solid = step(share, snowfall) * smoothstep(0.8, 2.2, away) * smoothstep(13.0, 9.0, away);
	return float4(wide, 1.0 + min(speed * 0.012 / wide, 4.0), seed.y < 0.45 ? lerp(0.46, 0.30, back) : seed.y < 0.75 ? lerp(1.0, 0.30, back) : 1.0, solid * 0.9);
}
