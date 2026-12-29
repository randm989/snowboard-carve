// Turns the finished picture into ink on warm paper. The browser page and Unreal compile this same
// text; each defines TEX, NOISE(uv), SCENE(uv) (display colour), DEPTH(uv) (metres) and HERO(uv) (1 where the player's
// rider is what shows, else 0) first.
// Anything dark becomes ink, pale snow becomes bare paper, white becomes white paint, and only a strong
// colour survives: the red scarf, and the dyes in BoardSim/core/Scarves.h that friends wear. sky.hlsl goes above this text and paints whatever is SKY_FROM
// metres away or more.

#define SKY_FROM 5500.0
#define FOLD_FADES 650.0
#define FOLD_GONE 1250.0

float Lum(float3 c) { return dot(c, float3(0.30, 0.59, 0.11)); }

// Short hairs of pulp lying in the sheet, a few to a hand's width. Returns how much of one is here.
float Strand(float2 at)
{
	at.x += 7.3 * frac(sin(floor(at.y) * 91.7) * 4375.85); // no rows to be seen
	float2 cell = floor(at);
	float3 luck = frac(sin(float3(dot(cell, float2(12.99, 78.23)), dot(cell, float2(39.35, 11.14)), dot(cell, float2(73.16, 52.24)))) * 4375.85);
	float2 from = at - cell - 0.28 - 0.44 * luck.xy;
	float turn = luck.z * 6.2831853, size = 0.10 + 0.16 * frac(luck.z * 7.0);
	float along = from.x * cos(turn) + from.y * sin(turn), off = from.y * cos(turn) - from.x * sin(turn);
	off += (luck.y - 0.5) * 5.0 * along * along; // curled
	return step(0.70, frac(luck.y * 5.0 + luck.x)) * smoothstep(0.034, 0.010, abs(off)) * smoothstep(size, size * 0.6, abs(along));
}

float3 Paper(TEX, float2 at)
{
	// at runs 0..1 up the screen. Fibre and stains belong to the sheet, so they stay still.
	float fibre = NOISE(at * 1.7).a + 0.5 * NOISE(at * 4.1).b - 0.75;
	float stain = NOISE(at * 0.31).r - 0.5;
	float3 sheet = float3(0.858, 0.813, 0.750) * (1.0 + 0.050 * fibre) + stain * float3(0.026, 0.012, -0.026);
	return sheet - Strand(at * float2(24.0, 27.0) + 0.3) * float3(0.07, 0.11, 0.16);
}

// Light in the air round a place worth finding, 0 to 1. dir: the way the pixel looks. away: how far off
// what it shows is. place: the middle of it from the eye, then its size, all in metres. Whatever stands
// in front stays dark against it, so a gap in the trees lights up and the trees round it do not.
float Beckoning(TEX, float3 dir, float away, float4 place, float seconds)
{
	float along = clamp(dot(place.xyz, dir), 0.0, away);
	float3 off = dir * along - place.xyz;
	off.z *= off.z > 0.0 ? 0.42 : 1.0; // it stands up like light through a gap, so it shows over a rise
	float glow = exp(-dot(off, off) / (place.w * place.w));
	// Broad soft shafts that lean one way and drift, so it is weather and not a lamp.
	float shaft = NOISE(float2((off.x - off.y) / place.w * 0.09 + off.z / place.w * 0.05 + seconds * 0.004, 0.27)).r;
	return glow * lerp(0.6, 1.15, smoothstep(0.35, 0.65, shaft));
}

// dir is the way this pixel looks and toSun points at the painted sun, as in sky.hlsl. mist, wash and night: 0 to 1.
// mist below 0 is air so clear that ink stays dark far away, for land that folds over the rider.
// fresh: 1 for the paler distance, the tinted washes and the rider who stands out, 0 for how it was before (core/Trials.h).
// close: 1 where the player's rider may be in this pixel or beside it, 0 where there is no need to look.
// ahead: the way the camera points. place: as in Beckoning. beckon: how strongly it calls, 0 to 1.
float3 Ink(TEX, float2 uv, float2 pixel, float seconds, float3 dir, float3 toSun, float mist, float wash, float night, float turned, float fall, float3 ahead, float4 place, float beckon, float fresh, float close)
{
	float2 at = float2(uv.x * pixel.y / pixel.x, uv.y);
	float air = mist;
	mist = max(mist, 0.0);
	float scale = pixel.y * 720.0; // sizes below are for a picture 720 high
	float frame = floor(seconds * 8.0); // the hand redraws the lines eight times a second
	// Only the broad noise bends the lines. The grain changes from pixel to pixel and would fray every edge.
	float2 hand = float2(NOISE(at * 1.3 + frame * float2(0.37, 0.61)).r, NOISE(at * 2.1 + frame * float2(0.13, 0.29)).r) - 0.5;
	float2 step1 = pixel / scale;
	float2 p = uv + hand * 3.4 * step1;

	float3 c = SCENE(p);
	float depth = DEPTH(p);
	float grain = NOISE(at * 3.1).b;
	float blot = NOISE(at * 2.3).r;
	float brush = NOISE(at * float2(2.0, 2.6) + 0.21).g;

	// Outlines where the depth bends sharply, pressed harder in some places than others.
	float w = 0.8 + 0.9 * NOISE(at * 1.9 + 0.5).r;
	float2 dx = float2(step1.x * w, 0.0), dy = float2(0.0, step1.y * w);
	float4 around = float4(DEPTH(p + dx), DEPTH(p - dx), DEPTH(p + dy), DEPTH(p - dy));
	float bend = max(abs(around.x + around.y - 2.0 * depth), abs(around.z + around.w - 2.0 * depth)) / max(depth, 0.5);
	float outline = smoothstep(0.02, 0.07, bend / (1.0 + depth * 0.03));

	// The player's rider is the blackest thing in the picture, but for cloth with a dye in it and the snow flying in front.
	// Whatever dark stands right behind them leaves a gap of bare paper, which on open snow is not seen.
	float hero = 0.0, gap = 0.0;
	[branch] if (fresh * close > 0.0)
	{
		hero = HERO(p);
		float wide = 2.2 + 3.6 * NOISE(at * 5.0 + 0.3).r;
		float round_ = 0.0;
		for (float i = 0.0; i < 8.0; i += 1.0) { round_ += HERO(p + float2(cos(i * 0.785398), sin(i * 0.785398)) * wide * step1); }
		gap = (1.0 - hero) * step(0.5, round_) * step(round_, 6.5); // with them on nearly every side it is a crack in the figure, not its rim
		float dull = 1.0 - smoothstep(0.25, 0.45, 1.0 - min(c.r, min(c.g, c.b)) / max(max(c.r, max(c.g, c.b)), 0.01));
		c *= 1.0 - 0.38 * fresh * hero * dull * smoothstep(0.62, 0.42, Lum(c));
	}

	// Tone: solid ink, then a wash whose edge creeps into the paper.
	float light = Lum(c);
	outline *= 1.0 - smoothstep(0.82, 0.90, light); // flying snow has no depth, so what it hides would show through as lines
	// Broad washes on snow stay calm, so that a track shows on them. Shadow edges, the darkest ink and
	// the palest wash still creep and speckle.
	float calm = smoothstep(0.28, 0.36, light) * smoothstep(0.72, 0.62, light);
	float wet = light + ((blot - 0.5) * 0.16 + (grain - 0.5) * 0.10) * (1.0 - 0.65 * calm);
	float ink = 0.93 * smoothstep(0.40, 0.06, wet) + 0.42 * smoothstep(0.74, 0.42, wet);
	ink *= 1.0 - 0.18 * smoothstep(0.62, 0.9, brush) * smoothstep(0.02, 0.2, light) * (1.0 - 0.85 * calm); // dry bristles, which look like rain on a broad wash

	// Bleeding: paper near something dark takes up a little of its ink.
	float r1 = 7.0 + 9.0 * blot;
	float nearby = 0.0;
	nearby += smoothstep(0.55, 0.1, Lum(SCENE(p + float2(r1, r1 * 0.4) * step1)));
	nearby += smoothstep(0.55, 0.1, Lum(SCENE(p + float2(-r1, r1 * 0.6) * step1)));
	nearby += smoothstep(0.55, 0.1, Lum(SCENE(p + float2(r1 * 0.3, -r1) * step1)));
	nearby += smoothstep(0.55, 0.1, Lum(SCENE(p + float2(-r1 * 0.5, -r1) * step1)));
	ink = max(ink, 0.075 * nearby * smoothstep(0.35, 0.75, blot));

	// Distance thins the ink until the far hill is hardly there.
	// A pixel on the rim of a far tree holds some of its ink, so it belongs to the tree and not the sky.
	depth = min(depth, min(min(around.x, around.y), min(around.z, around.w)));
	bool sky = depth > SKY_FROM;
	float haze = sky ? 1.0 : exp(-max(depth - 14.0, 0.0) / (170.0 * exp(-2.0 * air)));
	float4 shine = float4(0.0, 0.0, 0.0, 0.0);
	// Land that folds has no edge: far off it goes over into the painted country, which leans the same way.
	float gone = sky ? 1.0 : (air < 0.0 ? smoothstep(FOLD_FADES, FOLD_GONE, depth) : 0.0);
	if (!sky) { ink = saturate(max(ink, outline * 0.85) * lerp(0.16 * (1.0 - air), 1.0, haze)); }
	if (gone > 0.0)
	{
		float2 far_ = SkyInk(TEXARGS, dir, toSun, mist, wash, seconds, turned, fall);
		far_.x *= 1.0 - 0.25 * fresh; // or the mountains are as dark as what the rider goes past; at half they and the lake below nearly vanish in Unreal
		shine = SunPaint(TEXARGS, dir, toSun, mist, night, far_.y);
		shine.a *= gone;
		ink = sky ? max(ink, far_.x) : lerp(ink, far_.x, gone);
	}

	float glow = 0.0;
	if (beckon > 0.0)
	{
		float away = depth / max(dot(dir, ahead), 0.2);
		glow = saturate(beckon * Beckoning(TEXARGS, dir, away, place, seconds));
		ink *= 1.0 - 0.85 * glow;
	}

	// What a snowcat's lamps light is pale yellow, and nothing else in the picture is. The lamps themselves are the yellower ones.
	float most = max(c.r, 0.001), yellow = 1.0 - c.b / most;
	float lamplit = smoothstep(0.12, 0.30, yellow) * smoothstep(0.66, 0.56, yellow) * smoothstep(0.80, 0.88, c.g / most) * smoothstep(1.04, 1.0, c.g / most);
	ink *= 1.0 - lamplit * smoothstep(0.34, 0.42, yellow);

	float3 paper = Paper(TEXARGS, at);
	float2 middle = uv - 0.5;
	paper *= 1.0 - dot(middle, middle) * float3(0.06, 0.11, 0.17); // the sheet has browned toward its edges
	paper *= 1.0 - smoothstep(0.30, 0.50, wash) * (1.0 - mist) * float3(0.14, 0.22, 0.32); // late light warms and dims the sheet, falling snow hardly does
	paper = lerp(paper, float3(0.965, 0.95, 0.915), smoothstep(0.86, 0.97, light + (grain - 0.5) * 0.06) * haze);
	paper *= lerp(float3(1.0, 1.0, 1.0), float3(0.57, 0.60, 0.67), night); // after sunset the sheet turns cool and dim, white paint with it
	paper = lerp(paper, float3(0.985, 0.885, 0.655), lamplit * lerp(0.35, 0.92, saturate(night * 3.0)));
	paper = lerp(paper, float3(1.0, 0.935, 0.790), 0.85 * glow);
	paper = lerp(paper, shine.rgb, shine.a);
	// Ink is black in the lines and the deepest folds, and thins to a warm charcoal on whatever turns to the light.
	float3 black = lerp(float3(0.085, 0.078, 0.074), float3(0.250, 0.232, 0.216), smoothstep(0.02, 0.26, light + 0.10 * (blot - 0.5) + 0.05 * (grain - 0.5)) * (1.0 - 0.8 * outline));
	// Thin washes and the distance are cool against the warm paper, blue by day and plum in the evening. Solid ink stays black.
	float thin = sky ? 1.0 : max(smoothstep(0.30, 0.62, light) * (1.0 - outline) * (1.0 - hero), 0.75 * (1.0 - haze));
	float late = smoothstep(0.30, 0.50, wash) * (1.0 - mist);
	black = lerp(black, lerp(float3(0.140, 0.220, 0.350), float3(0.270, 0.165, 0.270), late), 0.80 * fresh * thin);
	ink *= 1.0 - 0.92 * fresh * gap;
	float3 result = lerp(paper, black, ink);

	// The scarf keeps its colour, with ink in its folds.
	float red = saturate((c.r - max(c.g, c.b) * 1.35) * 5.0);
	float3 rust = lerp(float3(0.42, 0.14, 0.08), float3(0.80, 0.36, 0.25), saturate(light * 2.8 + (blot - 0.5) * 0.35));
	// So does a friend's, in any other strong dye. Red is the one whose green outweighs its blue, and its paint is left as it was.
	float strong = max(c.r, max(c.g, c.b)), weak = min(c.r, min(c.g, c.b));
	red *= saturate(1.0 - 8.0 * (c.b - c.g) / max(strong, 0.01));
	float dyed = smoothstep(0.66, 0.80, 1.0 - weak / max(strong, 0.01)) * smoothstep(0.08, 0.18, strong) * (1.0 - red);
	float3 dye = sqrt(max(c, 0.0) / max(strong, 0.01));
	dye = lerp(dye, float3(0.58, 0.54, 0.50), 0.22) * (0.90 - 0.30 * Lum(dye)); // paint on old paper, and none of them glaring
	float3 worn = dye * lerp(0.45, 1.0, saturate(strong * 1.6 + (blot - 0.5) * 0.35));
	result = lerp(result, lerp(worn, black, outline * 0.6), dyed);
	result = lerp(result, lerp(rust, black, outline * 0.6), red);

	// Christmas lights (bulbs.hlsl) are brighter than any cloth or paint, so they stay clear and light, with no ink over them.
	float bulb = smoothstep(0.76, 0.88, strong) * smoothstep(0.62, 0.74, 1.0 - weak / max(strong, 0.01));
	return lerp(result, lerp(sqrt(max(c, 0.0) / max(strong, 0.01)), float3(1.0, 0.95, 0.85), 0.24), bulb);
}
