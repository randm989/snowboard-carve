// Bends the land round the rider, by the rows of BoardSim/core/Fold.h. `Folding::seen` there is the same in C++.
// `p` is a spot on the hill at rest and `n` a direction there, both on the simulation's axes in metres.
// Gives where the spot is seen or, with `way` 1, how the direction is turned.
// The host defines FOLD(row, k), which gives the k-th four numbers of a row.
float3 Folded(float3 p, float3 n, float way)
{
    const float last = 127.0; // Folding::count - 1
    float k = (p.x - FOLD(0, 2).x) / 7.0; // Folding::step
    float i = clamp(floor(k), 0.0, last - 1.0), t = clamp(k - i, 0.0, 1.0);
    int r = int(i);
    float4 seen = lerp(FOLD(r, 0), FOLD(r + 1, 0), t);
    float4 q = normalize(lerp(FOLD(r, 1), FOLD(r + 1, 1), t));
    float3 off = p - lerp(FOLD(r, 2), FOLD(r + 1, 2), t).xyz;
    // Across the hill it rolls up from its sides, as an arc of a circle and then straight on.
    float c = seen.w, y = clamp(off.y, -230.0, 230.0), past = off.y - y, a = y * c, s = sin(a), u = cos(a), h = sin(a * 0.5);
    float along = abs(c) < 0.000001 ? y : s / c, over = abs(c) < 0.000001 ? 0.0 : 2.0 * h * h / c;
    float3 bent = way > 0.5 ? float3(n.x, n.y * u - n.z * s, n.y * s + n.z * u) : float3(off.x, along + past * u - off.z * s, over + past * s + off.z * u);
    bent += 2.0 * cross(q.xyz, cross(q.xyz, bent) + q.w * bent);
    return way > 0.5 ? bent : seen.xyz + bent;
}

// Land that hangs over the rider lies in its own shade. `up` is how far it still faces the sky, 1 to -1.
float FoldShade(float up) { return lerp(0.62, 1.0, smoothstep(-0.5, 0.8, up)); }
