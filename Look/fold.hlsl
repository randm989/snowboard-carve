// Bends the land round the rider, by the rows of BoardSim/core/Fold.h. `Folding::seen` there is the same in C++.
// `p` is a spot on the hill at rest and `n` a direction there, both on the simulation's axes in metres.
// Gives where the spot is seen or, with `way` 1, how the direction is turned.
// The host defines FOLD(row, k), which gives the k-th four numbers of a row.
// `half_` is Folding::half.
// The land round one row, r: rolled up from its sides as an arc of a circle, rolled over about the line, then turned and moved with the row.
// `off` is how far the spot is from the line beside it, `on` how far that is from the row, and `over` the sine and cosine of the roll.
float3 FoldedBy(int r, float3 off, float3 on, float2 over_, float3 n, float way)
{
    float4 seen = FOLD(r, 0), q = FOLD(r, 1);
    float c = seen.w, y = clamp(off.y, -62.0, 62.0), beyond = off.y - y; // Folding::wide / 2
    float a = y * c, s = sin(a), u = cos(a), h = sin(a * 0.5);
    float along = abs(c) < 0.000001 ? y : s / c, over = abs(c) < 0.000001 ? 0.0 : 2.0 * h * h / c;
    float3 bent = way > 0.5 ? float3(n.x, n.y * u - n.z * s, n.y * s + n.z * u) : float3(off.x, along + beyond * u - off.z * s, over + beyond * s + off.z * u);
    bent = float3(bent.x, bent.y * over_.y - bent.z * over_.x, bent.y * over_.x + bent.z * over_.y);
    if (way < 0.5) { bent += on; }
    bent += 2.0 * cross(q.xyz, cross(q.xyz, bent) + q.w * bent);
    return way > 0.5 ? bent : seen.xyz + bent;
}
// How much lower than at rest the snow is drawn that has yet to rise, `out_` m to the right of the line. As Folding::Lift::at.
// `wall`: how much of the wall on one side has yet to rise, as Heave::wallAt.
float FoldWall(float out_, float half_)
{
    float arc = min(8.0, 0.5 * half_), radius = arc * 1.05146, u = out_ - (half_ - 1.6 - arc);
    if (u <= 0.0) { return 0.0; }
    if (u < arc) { return radius - sqrt(radius * radius - u * u); }
    return u < arc + 1.6 ? 0.72654 * arc + (u - arc) * 3.0777 : (0.72654 * arc + 4.9243) * (1.0 - smoothstep(0.0, 24.0, u - arc - 5.6));
}
float FoldShort(float up, float slope, float wall, float out_, float half_)
{
    float side = wall == 0.0 ? 0.0 : abs(wall) * FoldWall(wall < 0.0 ? -out_ : out_, half_);
    return side + (up + abs(slope) * half_ - slope * clamp(out_, -half_, half_)) * (1.0 - smoothstep(0.0, 14.0, abs(out_) - half_)); // Heave::side
}
float FoldPick(float4 of, int k) { return k == 0 ? of.x : k == 1 ? of.y : k == 2 ? of.z : of.w; }
// What has an edge and has yet to rise, `out_` m from the line: how much lower the snow is drawn there, and how fast that changes down the hill
// and across it. Folding::Strip.
float3 FoldEdge(float x, float out_)
{
    float3 all = float3(0.0, 0.0, 0.0);
    for (int s = 0; s < 16; s++) // Folding::strips
    {
        float4 head = FOLD(s * 8, 6);
        float at = head.y > 0.0 ? (x - head.x) / head.y : -1.0, aside = head.y > 0.0 ? clamp((abs(out_) - head.z) / head.w, 0.0, 1.0) : 1.0;
        if (at >= 0.0 && at < 27.0 && aside < 1.0) // Folding::points - 1
        {
            int j = int(at), k = j + 1;
            float a = FoldPick(FOLD(s * 8 + 1 + j / 4, 6), j - (j / 4) * 4), b = FoldPick(FOLD(s * 8 + 1 + k / 4, 6), k - (k / 4) * 4), t = at - float(j), high = lerp(a, b, j == 0 || j == 26 ? t * t * (3.0 - 2.0 * t) : t); // round at the edges, as Curve::through
            float across = 1.0 - aside * aside * (3.0 - 2.0 * aside); // Heave::across
            all += float3(high * across, (b - a) / head.y * across, -high * 6.0 * aside * (1.0 - aside) / head.w * (out_ < 0.0 ? -1.0 : 1.0));
        }
    }
    return all;
}
float3 Folded(float3 p, float3 n, float way, float half_)
{
    const float last = 127.0; // Folding::count - 1
    float k = (p.x - FOLD(0, 2).x) / 14.0; // Folding::step
    float i = clamp(floor(k), 0.0, last - 1.0), t = smoothstep(0.0, 1.0, k - i);
    int r = int(i);
    float in_ = saturate(k - i), part = min(3.0, floor(in_ * 4.0)), rest = in_ * 4.0 - part; // Folding::lifts
    float4 ups = FOLD(r, 3), slopes = FOLD(r, 4), walls = FOLD(r, 5);
    int s = int(part);
    float3 now = float3(FoldPick(ups, s), FoldPick(slopes, s), FoldPick(walls, s));
    float3 next = s < 3 ? float3(FoldPick(ups, s + 1), FoldPick(slopes, s + 1), FoldPick(walls, s + 1)) : float3(FOLD(r + 1, 3).x, FOLD(r + 1, 4).x, FOLD(r + 1, 5).x);
    float3 low = lerp(now, next, rest);
    float3 one = FOLD(r, 2).xyz, two = FOLD(r + 1, 2).xyz, mid = lerp(one, two, k - i), off = p - mid;
    if (dot(abs(now) + abs(next), float3(1.0, 1.0, 1.0)) > 0.00001)
    {
        float here = FoldShort(low.x, low.y, low.z, off.y, half_);
        if (way > 0.5) // the snow leans as it is drawn, and not as it will
        {
            float along = (FoldShort(next.x, next.y, next.z, off.y, half_) - FoldShort(now.x, now.y, now.z, off.y, half_)) / 3.5; // step / lifts
            float across = (FoldShort(low.x, low.y, low.z, off.y + 0.5, half_) - FoldShort(low.x, low.y, low.z, off.y - 0.5, half_));
            n = normalize(n + float3(along, across, 0.0) * n.z);
        }
        off.z -= here;
    }
    float3 edge = FoldEdge(p.x, off.y);
    if (abs(edge.x) + abs(edge.y) + abs(edge.z) > 0.00001)
    {
        if (way > 0.5) { n = normalize(n + float3(edge.y, edge.z, 0.0) * n.z); }
        off.z -= edge.x;
    }
    float turned = lerp(FOLD(r, 2).w, FOLD(r + 1, 2).w, in_);
    float2 over_ = float2(sin(turned), cos(turned));
    return lerp(FoldedBy(r, off, mid - one, over_, n, way), FoldedBy(r + 1, off, mid - two, over_, n, way), t);
}

// Land that hangs over the rider lies in its own shade. `up` is how far it still faces the sky, 1 to -1.
float FoldShade(float up) { return lerp(0.84, 1.0, smoothstep(-0.5, 0.8, up)); }

// How much of a wave's near side this spot is, 0 to 1, on a hill that turns into a sea from `from` to `to` metres down it (Layout::seaFrom).
// `n` is the way the snow faces as it is drawn. The hill there falls about 14 degrees, so what is flatter than that stands up to the rider.
float FoldSea(float x, float3 n, float from, float to)
{
    return smoothstep(0.235, 0.05, n.x) * smoothstep(from, from + 50.0, x) * (1.0 - smoothstep(to - 40.0, to, x));
}
