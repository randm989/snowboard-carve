// A tree that folds at the trunk (BoardSim/core/Snaps.h). Everything that grows from above the hinge is turned about it as one piece.
// Shared by make_look.py and rig/main.js. Points are in metres from the foot: x downhill, y to the right, z up.

// How far over the piece is that a point belongs to. Boughs hang down from where they grow, so far out it counts as higher.
float SnapTurn(float3 at, float angle, float high)
{
	return angle * smoothstep(high - 0.12, high + 0.12, at.z + 0.30 * length(at.xy));
}

float3 SnapTurned(float3 p, float turn)
{
	float c = cos(turn), s = sin(turn);
	return float3(p.x, p.y * c + p.z * s, p.z * c - p.y * s);
}

// Where a point of the tree goes. The boughs round the hinge break off as it folds, and a bare trunk shows there.
// at: the point on the tree as it was made, p: where it is by now.
float3 SnapPlaced(float3 p, float3 at, float angle, float high)
{
	float grows = at.z + 0.30 * length(at.xy);
	float torn = (1.0 - smoothstep(1.0, 1.35, abs(grows - high))) * smoothstep(0.15, 0.8, abs(angle));
	p.xy *= lerp(1.0, min(1.0, 0.17 / max(length(p.xy), 0.01)), torn);
	p.z = lerp(p.z, grows, torn);
	float3 hinge = float3(0.0, 0.0, high);
	return SnapTurned(p - hinge, SnapTurn(at, angle, high)) + hinge;
}
