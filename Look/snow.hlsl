// How the snow is drawn, before Ink sees it. Shared like ink.hlsl; the caller defines TEX,
// WASH(uv) (the noise texture, filtered), GRIT(uv, level) (its blue grain, from the given one of its smaller sizes), BARE(uv) (the same at full size, for use inside a loop), TRACK(uv) (the heights from Snow.h: metres, wear),
// BRISTLES(uv, across, up) (dry brush strokes along u, evenly spread over 0 to 1, with how uv changes from pixel to pixel) and BRANCH
// (skip what an if leaves out; reading the heights is a good part of the snow's cost).

// One old track: a rider's line down the hill, wandering between long turns. Returns its ink.
float OldTrack(float2 xy, float id, float worn)
{
	float bend = xy.x / (9.0 + 3.0 * frac(id * 0.618)) + id * 2.4;
	float swing = 2.2 + 3.0 * frac(id * 0.377);
	float line_ = (frac(id * 0.7548) - 0.5) * 48.0 + swing * sin(bend) + 5.0 * sin(xy.x * 0.017 + id);
	float slant = swing * cos(bend) / 10.5; // how far across the hill it heads here
	float off = abs(xy.y - line_) / sqrt(1.0 + slant * slant);
	float wide = 0.035 + 0.10 * (1.0 - abs(cos(bend))); // skidded wider through the turns
	return smoothstep(wide + 0.03, wide * 0.4, off) * worn;
}

// Crumbs of snow lying about, each a dab of shade with a lit side. They are the size of a fist and stay
// where they are, so the eye reads speed from how they go by. Returns shade, less 0 where lit.
float Crumbs(float2 xy, float2 sunward)
{
	float2 cell = floor(xy / 1.1);
	float3 luck = frac(sin(float3(dot(cell, float2(12.99, 78.23)), dot(cell, float2(39.35, 11.14)), dot(cell, float2(73.16, 52.24)))) * 4375.85);
	float size = 0.022 + 0.060 * luck.z * luck.z * luck.z;
	float2 from = xy - (cell + 0.2 + 0.6 * luck.xy) * 1.1;
	float here = step(0.52, frac(luck.x * 7.0 + luck.y * 3.0));
	float turn = atan2(from.y, from.x);
	size *= 0.85 + 0.22 * sin(turn * 3.0 + luck.x * 20.0) + 0.16 * sin(turn * 5.0 + luck.y * 20.0); // broken, not round
	float along = dot(from, sunward), across = dot(from, float2(-sunward.y, sunward.x));
	float shade = smoothstep(1.0, 0.55, length(float2((along + size * 1.6) / (size * 2.6), across / size)));
	float lit = smoothstep(1.0, 0.5, length(from) / size);
	return here * (shade * (1.0 - lit) - 0.30 * lit);
}

// The rough skin of packed snow: crumbs and scrapes a few centimetres wide. Returns how it leans, above 0 toward the sun.
// It is taken from two looks at the same noise, a little apart on the way to the sun, so it turns with the light. Both name the
// size of the noise to read, by how much snow a pixel covers: the usual careful filtering reads it many times over on a slant.
float Crust(TEX, float2 xy, float2 sunward, float2 dx, float2 dy)
{
	const float size = 0.19, apart = 0.022; // so that the grain is about 3 cm, and comes round again only after 5 m
	float level = max(0.0, 0.25 * log2(max(dot(dx, dx), dot(dy, dy)) * min(dot(dx, dx), dot(dy, dy)) + 1e-20) + log2(size * 512.0));
	return (GRIT(xy * size, level) - GRIT((xy + sunward * apart) * size, level)) * 2.0;
}

// How much ink Ink lays on snow of this value, near enough.
float Inked(float value) { return 0.93 * smoothstep(0.40, 0.06, value) + 0.42 * smoothstep(0.74, 0.42, value); }

// Which way a track runs at this spot, from the snow round it: across it the ground rises on both sides, or falls one
// way. Returns the direction across, as a vector turned twice as far, so that both ways along a track are the same.
float2 Across(TEX, float2 at, float2 lean, float here)
{
	const float reach = 1024.0 * 0.04;
	float2 turn = float2(lean.x * lean.x - lean.y * lean.y, 2.0 * lean.x * lean.y) * 0.5;
	for (float i = 0.0; i < 8.0; i += 1.0)
	{
		float a = i * 0.7853982 + step(4.0, i) * 0.3926991, arm = i < 4.0 ? 0.14 : 0.30;
		float2 way = float2(cos(a), sin(a)) * arm / reach;
		float ahead = TRACK(at + way).x - here, behind = TRACK(at - way).x - here;
		turn += (max(ahead + behind, 0.0) + 0.7 * abs(ahead - behind)) / arm * float2(cos(2.0 * a), sin(2.0 * a));
	}
	return turn;
}

// The strokes of a brush dragged along a track. cover: how much of the snow the paint covers, 0 to 1. The strokes lie in
// one of 16 directions and are mixed where two meet, because a grain that turned with the track would swim.
float Dragged(TEX, float2 xy, float2 across, float cover, float2 dx, float2 dy)
{
	const float2 size = float2(0.42, 0.85); // strokes to a metre: along, across
	float a = (atan2(across.y, across.x) * 0.5 + 1.5707963) * 16.0 / 3.1415927;
	float first = floor(a), mixed = smoothstep(0.3, 0.7, a - first), paint = 0.0;
	for (float i = 0.0; i < 2.0; i += 1.0)
	{
		float k = first + i, b = k * 3.1415927 / 16.0;
		k -= 16.0 * floor(k / 16.0);
		float2 u = float2(cos(b), sin(b)), v = float2(-u.y, u.x);
		float bristle = BRISTLES(float2(dot(xy, u), dot(xy, v)) * size + k * 0.37, float2(dot(dx, u), dot(dx, v)) * size, float2(dot(dy, u), dot(dy, v)) * size);
		paint += (i < 0.5 ? 1.0 - mixed : mixed) * smoothstep(-0.10, 0.10, bristle - 1.0 + cover * 1.2 - 0.1);
	}
	return paint;
}

// How ice is drawn: 0 a grey sheen, 1 black ice, 2 black ice that shines, 3 a mirror. Eye: from the ground here to the camera, in metres, x down the
// hill. Both are set before SnowValue is called. Glazed: how much of what it returned is bare ice, 0 to 1.
float IceLook, Glazed;
float3 Eye;

// Cracks in a sheet of ice: straight ones that part it into plates of about 1/size metres. Returns how far the nearest one is, in metres.
float Cracked(float2 xy, float size)
{
	float2 at = xy * size, cell = floor(at), nearest = float2(0.0, 0.0);
	float first = 9.0, second = 9.0;
	for (int k = 0; k < 9; k++)
	{
		float2 c = cell + float2(fmod(float(k), 3.0) - 1.0, floor(float(k) / 3.0) - 1.0);
		float2 to = c + frac(sin(float2(dot(c, float2(12.99, 78.23)), dot(c, float2(39.35, 11.14)))) * 4375.85) - at;
		float d = dot(to, to);
		if (d < first) { first = d; nearest = to; }
	}
	for (int k = 0; k < 25; k++)
	{
		float2 c = cell + float2(fmod(float(k), 5.0) - 2.0, floor(float(k) / 5.0) - 2.0);
		float2 to = c + frac(sin(float2(dot(c, float2(12.99, 78.23)), dot(c, float2(39.35, 11.14)))) * 4375.85) - at, apart = to - nearest;
		if (dot(apart, apart) > 0.0001) { second = min(second, dot(0.5 * (nearest + to), normalize(apart))); }
	}
	return second / size;
}

// Bare ice in place of snow. Where the hill is only partly icy it lies in sheets with an edge, more of them the icier it is, so that
// there is never a vague grey that could as well be shade.
float Glaze(TEX, float value, float2 xy, float3 up, float ice, float3 toSun, float away)
{
	float patchy = smoothstep(0.32, 0.68, 0.65 * WASH(xy * 0.075).r + 0.35 * WASH(xy * float2(0.16, 0.31) + 0.4).r);
	float over = ice - 0.06 - 0.48 * patchy, soft = max(fwidth(over), 0.004);
	Glazed = smoothstep(-soft, soft, over);
	float pixel = max(length(ddx(xy)), length(ddy(xy))), blot = WASH(xy * 0.19).r;
	float rim = smoothstep(0.075, 0.0, over); // 1 at the edge of a sheet, 0 well inside
	float plates = Cracked(xy, 0.40), small = Cracked(xy * float2(1.0, 0.8) + 7.0, 1.1);
	float broken = smoothstep(0.42, 0.56, WASH(xy * 0.13 + 0.7).r);
	float wide = 0.014 + 0.026 * broken;
	float crack = smoothstep(wide + pixel, wide * 0.3, plates) * smoothstep(55.0, 14.0, away) * lerp(0.6, 1.0, broken);
	crack = max(crack, 0.7 * broken * smoothstep(0.008 + pixel, 0.002, small) * smoothstep(16.0, 7.0, away));
	float dust = smoothstep(0.62, 0.80, WASH(float2(xy.y * 0.25, xy.x * 0.06)).g); // snow the wind has left in streaks
	float sheet = value;
	// Ice outdoors is not glass: it is bumpy, scuffed and cloudy. The bumps lie on the ground and push what is mirrored about, and where it is cloudy little is.
	float bumps = (WASH(xy * 0.55).r - 0.5) + 0.7 * (WASH(xy * float2(1.1, 1.7) + 0.3).r - 0.5), scuffs = WASH(xy * 2.3).b - 0.5;
	float cloudy = smoothstep(0.42, 0.66, 0.7 * WASH(xy * 0.16 + 0.55).r + 0.3 * WASH(float2(xy.y * 0.5, xy.x * 0.11)).g);
	if (IceLook < 1.5)
	{
		// Clear ice over dark water.
		sheet = 0.07 + 0.10 * smoothstep(0.45, 0.7, blot);
		sheet = lerp(sheet, 0.42, 0.55 * dust);
		sheet = lerp(sheet, 0.95, crack);
		sheet = lerp(sheet, 0.98, smoothstep(0.35, 0.85, rim) * 0.85); // frost along its edge
	}
	else if (IceLook < 2.5)
	{
		// Black ice that shines: clear and dark, with the bright sky standing in it as tall white streaks. They hang straight up and down in the
		// picture, which neither rock nor bare ground does.
		float3 seen = normalize(-Eye), back = seen - 2.0 * dot(seen, up) * up;
		float turn = atan2(back.y, back.x);
		float streak = WASH(float2((turn + 0.05 * bumps) * 1.3, 0.31)).r;
		// Snow is as pale as the shine, so among snow, and far off, there is less of it: there the dark is what says ice.
		float less = max(smoothstep(0.70, 0.40, ice), smoothstep(12.0, 30.0, away));
		float gleam = smoothstep(0.50, 0.64, streak - 0.07 * less + 0.07 * bumps + 0.07 * scuffs);
		gleam = max(gleam, 0.8 * smoothstep(0.93, 1.0, dot(normalize(back.xy), normalize(toSun.xy)) + 0.02 * bumps));
		gleam *= (0.92 - 0.35 * cloudy) * (1.0 - 0.45 * less);
		sheet = 0.06 + 0.07 * smoothstep(0.45, 0.7, blot);
		sheet = lerp(sheet, 0.95, 0.8 * crack);
		sheet = lerp(sheet, 0.95, gleam);
		sheet = lerp(sheet, 0.50 + 0.25 * scuffs, 0.15 * cloudy * (1.0 - gleam));
		sheet = lerp(sheet, 0.98, smoothstep(0.35, 0.85, rim) * 0.85);
	}
	else
	{
		// A polished sheet. What it mirrors hangs down in it toward the eye, straight up and down in the picture, while everything on snow runs along the hill.
		float3 seen = normalize(-Eye), back = seen - 2.0 * dot(seen, up) * up;
		float turn = atan2(back.y, back.x) + 0.05 * bumps, high_ = back.z / max(length(back.xy), 0.001) + 0.10 * bumps + 0.05 * scuffs;
		float woods = 0.16 + 0.44 * smoothstep(0.35, 0.70, WASH(float2(turn * 1.1, 0.31)).r);
		float mirrored = smoothstep(woods + 0.20, woods - 0.06, high_);
		sheet = lerp(0.93 + 0.10 * scuffs, 0.13, mirrored * (1.0 - 0.30 * cloudy));
		sheet = lerp(sheet, 0.70 + 0.20 * scuffs, 0.25 * cloudy);
		float2 sun = normalize(toSun.xy);
		float glare = 0.7 * smoothstep(0.93, 1.0, dot(normalize(back.xy), sun) + 0.02 * bumps);
		sheet = lerp(sheet, 1.0, glare);
		sheet = lerp(sheet, sheet > 0.6 ? 0.55 : 0.75, crack * 0.4);
		sheet = lerp(sheet, 0.10, smoothstep(0.55, 1.0, rim)); // a pen line round it
	}
	return lerp(value, sheet, Glazed);
}

// seconds: for snow blowing low across the hill. xy: metres, x down the hill. up: the ground's own upward normal. centre: middle of the grid,
// metres. ice: how icy it is, 0 to 1. firm: 1 on packed snow, 0 in soft powder, which stays smooth. toSun: at the sun, of length 1.
// oldTracks: 1 to draw other riders' faint lines, 0 on the open mountain, where every line is a real one.
// high: 1 above the trees, where the ribs of the mountain are drawn by their dark and their bright side.
// board: which way the board points, as long as it is near the snow: 1 on it, 0 well clear of it.
// Returns how light the snow is: 0.8 is bare paper, 1 is white paint, less is ink.
float SnowValue(TEX, float2 xy, float3 up, float2 centre, float ice, float firm, float3 toSun, float seconds, float oldTracks, float high, float2 board)
{
	const float cell = 0.04, reach = 1024.0 * 0.04;
	float2 dx = ddx(xy), dy = ddy(xy);
	// The grid follows the rider, so what it holds is only good near them.
	float2 off = abs(xy - centre) / (reach * 0.5);
	float inside = 1.0 - smoothstep(0.85, 0.97, max(off.x, off.y));
	float2 at = xy / reach;
	float e = cell / reach;
	float2 here = float2(0.0, 0.0), lean = here;
	BRANCH if (inside > 0.0)
	{
		here = TRACK(at) * inside;
		lean = float2(TRACK(at + float2(e, 0.0)).x - TRACK(at - float2(e, 0.0)).x, TRACK(at + float2(0.0, e)).x - TRACK(at - float2(0.0, e)).x) * inside / (2.0 * cell);
	}

	float blot = WASH(xy * 0.23).r, grain = WASH(xy * 1.9).b;
	float value = 0.8;
	float sunlit = saturate(dot(up, toSun) / toSun.z), steep = smoothstep(0.02, 0.16, 1.0 - up.z);
	float away = length(xy - centre);
	float quiet = lerp(0.65, 1.0, smoothstep(5.0, 14.0, away)); // near the rider their own trail comes first
	float shaded = steep * (1.0 - sunlit); // a bank turned from the sun: big, and near the rider for a long time

	// Long dry strokes down the hill. They are the snow's texture and what shows the speed.
	float broad = WASH(xy * 0.041).r;
	float stroke = WASH(float2(xy.y * 0.21, xy.x * 0.035)).g * (0.62 + 0.38 * broad);
	value -= 0.22 * quiet * smoothstep(0.68, 0.88, stroke);
	// Short wind ripples across the hill, in drifts. They go by under the board, so they show how fast it is.
	float ripple = WASH(float2(xy.x * 0.42 + 0.5 * sin(xy.y * 0.5), xy.y * 0.075)).g * (0.45 + 0.55 * WASH(xy * 0.027 + 0.3).r);
	value -= 0.17 * quiet * smoothstep(0.62, 0.80, ripple);
	// Things left on the hill, near enough to see. They fade out before they are too small to draw.
	float fresh = 1.0 - here.y; // the board has been over it
	if (away < 70.0 && oldTracks > 0.0 && high < 0.5) // nobody has been up there before you
	{
		float worn = 0.0;
		for (int i = 0; i < 6; i++) { worn = max(worn, OldTrack(xy, float(i) + 1.0, 0.55 + 0.45 * grain)); }
		value -= 0.09 * oldTracks * worn * (1.0 - 0.7 * shaded) * fresh * smoothstep(70.0, 30.0, away) * (1.0 - ice);
	}
	if (away < 30.0) { value -= 0.34 * Crumbs(xy, normalize(toSun.xy)) * fresh * smoothstep(30.0, 14.0, away) * (1.0 - ice); }
	// The grain of packed snow, in patches: each crumb has a side in the light and a side that is not. It lies under the strokes,
	// so it is faint, and it is gone before it is too small to draw.
	float rough = firm * (1.0 - ice) * fresh * smoothstep(20.0, 7.0, away);
	BRANCH if (rough > 0.01)
	{
		float leaning = Crust(TEXARGS, xy, normalize(toSun.xy), dx, dy) * lerp(0.45, 1.0, smoothstep(0.35, 0.70, 0.5 * (blot + broad)));
		value += rough * (0.11 * smoothstep(0.12, 0.50, leaning) - 0.17 * smoothstep(0.14, 0.55, -leaning));
	}
	// Loose snow blowing low across the hill in thin veils, slower than a rider.
	float2 blown = float2(xy.x * 0.50 + 0.9 * sin(xy.y * 0.11) + seconds * 0.35, xy.y * 0.030 - seconds * 0.11);
	float veil = WASH(blown).g * (0.40 + 0.60 * WASH(xy * 0.017 - seconds * float2(0.004, 0.02)).r);
	value += 0.13 * smoothstep(0.52, 0.86, veil) * smoothstep(90.0, 40.0, away);
	// Steep banks take a wash, and so does ground that rises toward the rider, so that a
	// jump or a roller shows up from far away. A bank turned from the sun is dark enough already.
	float wash = (0.80 + 0.20 * blot) * lerp(0.1, 1.0, sunlit);
	value -= 0.17 * steep * wash;
	value += 0.24 * shaded; // so it stays a pale wash and does not outweigh the rest of the picture
	value -= 0.34 * smoothstep(0.02, -0.12, up.x) * wash;

	// On the open mountain, land that is steeper than the hill, or leans away from the sun more than the hill does, takes a
	// brushed wash. It is what shows a headwall, a chute or a lip on snow with no trees. It is heavier far off, where the air thins it.
	float dry = 0.5 * (WASH(float2(xy.y * 0.043, xy.x * 0.006)).g - 0.5); // drags down the hill
	float form = max(smoothstep(0.02, 0.18, dot(float3(0.17, 0.0, 0.985) - up, toSun) + 0.08 * dry), 0.9 * smoothstep(0.028, 0.075, 1.0 - up.z + 0.03 * dry));
	value -= (1.0 - oldTracks) * form * (0.13 + 0.36 * smoothstep(40.0, 260.0, away)) * (0.75 + 0.25 * blot);

	// Above the trees nothing else throws a shadow, so there a rib's side toward the sun stays paper, and its far side takes a
	// broad wash with a dry edge along the crest. The hill's own steepness is left out, or both sides would be grey.
	float across = -up.y * (toSun.y < 0.0 ? -1.0 : 1.0); // above 0 it is turned from the sun
	value += high * (0.17 * steep * wash - 0.24 * shaded);
	float worked = 0.16 * dry + 0.12 * (WASH(xy * 0.085).r - 0.5) + 0.05 * (grain - 0.5); // no edge the wind has made is even
	value -= high * (0.78 * smoothstep(0.03, 0.20, across + worked) + 0.36 * smoothstep(0.16, 0.50, across + worked)) * (0.28 + 0.08 * blot) * (0.85 + 0.30 * grain * smoothstep(60.0, 15.0, away));
	// What faces the sun is white paint. The wide land beside the run is steeper than a rib and would be one white sheet, so it gets less.
	float bright = -across + 0.5 * worked;
	value += high * 0.20 * smoothstep(0.015, 0.21, bright) * (1.0 - 0.6 * smoothstep(0.24, 0.36, bright));
	// Loose snow has slid down it: fine grooves in sheaves, that run a little aside and stop.
	float2 slid = float2(xy.y + 1.1 * sin(xy.x * 0.031 + 0.12 * xy.y), xy.x);
	float sheaf = smoothstep(0.40, 0.62, WASH(float2(slid.x * 0.045, slid.y * 0.011) + 0.2).r);
	value -= high * 0.15 * quiet * sheaf * smoothstep(0.52, 0.76, WASH(float2(slid.x * 0.62, slid.y * 0.016)).g) * smoothstep(220.0, 60.0, away);

	// Ice is a scraped, darker sheen.
	Glazed = 0.0;
	BRANCH if (ice > 0.02 && IceLook > 0.5) { value = Glaze(TEXARGS, value, xy, up, ice, toSun, away); }
	else { value -= ice * (0.20 + 0.26 * WASH(float2(xy.y * 0.6, xy.x * 0.09)).g); }

	// The track is a dent, and is drawn by the light in it, all of it from the heights: the wall toward the sun throws a
	// shadow over the floor, the far wall and the outside of the bank catch the light, and the floor itself stays close to
	// paper. So a carve reads as a cut with snow turned up beside it, and a glide as two faint lines.
	float deep = -here.x;
	float marked = saturate(here.y * 4.0);
	float pressed = smoothstep(0.001, 0.007, deep) * smoothstep(0.02, 0.16, here.y);
	float cut = saturate(deep / 0.10); // a firm edge cuts about 8 cm
	float2 sunward = normalize(toSun.xy);
	float turned = dot(lean, sunward); // above 0 it is turned from the sun
	float drag = WASH(float2(xy.y * 0.55, xy.x * 0.12) + 0.4).g; // bristles dragged through it
	// How far the snow toward the sun stands above the light that would reach here.
	float hidden = 0.0;
	float near = inside * smoothstep(20.0, 8.0, away); // slowly, or a dark edge springs up as the rider nears a track
	BRANCH if (near > 0.0)
	{
		float climb = max(0.30, toSun.z / length(toSun.xy)); // a lower sun would fill every dent with ink, and then it is a stripe
		float top = here.x;
		top = max(top, TRACK(at + sunward * (0.05 / reach)).x - 0.05 * climb);
		top = max(top, TRACK(at + sunward * (0.10 / reach)).x - 0.10 * climb);
		top = max(top, TRACK(at + sunward * (0.17 / reach)).x - 0.17 * climb);
		hidden = max(top, TRACK(at + sunward * (0.28 / reach)).x - 0.28 * climb) - here.x;
	}
	float shadow = smoothstep(0.002, 0.014, hidden) * near;
	value += pressed * (0.8 - value) * 0.7; // it wipes out the strokes and ripples that were there
	value -= pressed * (0.07 + 0.06 * grain + 0.15 * smoothstep(0.02, 0.05, deep) * smoothstep(0.16, 0.08, deep) * (0.6 + 0.4 * drag));
	value -= max(shadow * (0.36 + 0.14 * cut) * (0.80 + 0.40 * drag * blot), 0.50 * saturate(turned * 0.8) * marked);
	// Whatever faces the sun is white paint: the far wall of a cut, and the near side of a bank.
	value += 0.26 * marked * smoothstep(0.10, 0.45, -turned) * (1.0 - shadow);
	float heap = smoothstep(0.004, 0.020, here.x) * marked;
	value += heap * 0.13 * saturate(0.6 - turned * 3.0) * (1.0 - shadow);
	// Ice hardly dents. What touched it left a pale, brushed scratch in the dark sheen.
	value = lerp(value, 0.93, saturate(ice * 1.6) * saturate(here.y * 2.0) * (1.0 - pressed) * (0.35 + 0.65 * smoothstep(0.30, 0.62, drag)));
	value = max(value, 0.22 + 0.10 * smoothstep(0.10, 0.20, deep)); // a trench is lit from all sides
	// Near the eye all of that is laid on with a dry brush: strokes of real ink and white paint along the track, as much of
	// each as gives the same tone, so that further off they run together into the plain washes above and in Trails.h.
	float brushed = smoothstep(0.02, 0.14, here.y) * near * (1.0 - ice);
	BRANCH if (brushed > 0.01 && abs(value - 0.8) > 0.01)
	{
		float2 across = Across(TEXARGS, at, lean, here.x);
		const float inky = 0.20, white = 1.0;
		float painted = value < 0.8 ? lerp(lerp(0.8, value, 0.5), inky, 0.8 * Dragged(TEXARGS, xy, across, saturate(1.3 * Inked(value) / Inked(inky) + 0.06 * pressed), dx, dy))
			: lerp(0.8, white, Dragged(TEXARGS, xy + 0.5, across, saturate((value - 0.8) / 0.16), dx, dy));
		value = lerp(value, painted, brushed);
	}
	// The board shades the snow right under and beside it, so that it sits on the hill and does not hover.
	float touching = length(board);
	if (touching > 0.01 && away < 1.2)
	{
		float2 along = board / touching, off = abs(float2(dot(xy - centre, along), dot(xy - centre, float2(-along.y, along.x))));
		float gap = length(max(off - float2(0.68, 0.11), 0.0));
		float above = here.x - TRACK(centre / (1024.0 * cell)).x; // snow standing higher than a board sunk in it is not under it
		value -= 0.38 * touching * smoothstep(0.09, 0.0, gap) * smoothstep(0.10, 0.04, above);
	}
	return clamp(value, 0.06, 1.0);
}

// The near side of a wave takes a wash that is laid on along the wave with a dry brush. sea: how much of one this is, from FoldSea.
float Swell(TEX, float value, float2 xy, float sea)
{
	float brush = WASH(float2(xy.x * 0.21, xy.y * 0.028) + 0.2).g, blot = WASH(xy * 0.11).r;
	return value - 0.46 * smoothstep(0.0, 0.7, sea + 0.55 * (brush - 0.5) * smoothstep(0.0, 0.25, sea)) * (0.80 + 0.20 * blot);
}

// The standing shadows from ShadeMap.h. The caller defines SHADE(uv): 1 in full sun, then 1 under open sky. frame: the map's
// corner in metres, then one over its size in metres. Returns both, as they are to be drawn.
float2 StandingLight(TEX, float2 xy, float4 frame)
{
	float2 at = (xy - frame.xy) * frame.zw;
	float2 off = abs(at - 0.5) * 2.0;
	// Laid on with a brush: the edge wanders, and dries into streaks down the hill.
	float brush = WASH(float2(xy.y * 0.21, xy.x * 0.035) + 0.6).g;
	at += (WASH(xy * 0.13).rg - 0.5) * float2(1.1, 0.5) * frame.zw;
	float2 lit = lerp(SHADE(at), float2(1.0, 1.0), smoothstep(0.94, 1.0, max(off.x, off.y)));
	return float2(lerp(lit.x, 1.0, smoothstep(0.45, 0.85, brush) * lerp(0.48, 0.15, smoothstep(0.7, 0.2, lit.x))), lerp(lit.y, 1.0, 0.35 * smoothstep(0.45, 0.85, brush)));
}

// How far the wind has carved this spot of the untouched snow above the hill, in metres: soft ridges lying across
// the slope, in drifts. They are too low to draw by themselves, and only LowSun shows them.
float Carved(TEX, float2 xy)
{
	float ridge = BARE(float2(xy.x * 0.23 + 0.35 * sin(xy.y * 0.4), xy.y * 0.060)).r;
	return 0.032 * smoothstep(0.50, 0.85, ridge) * smoothstep(0.35, 0.65, BARE(xy * 0.011 + 0.3).r);
}

// The long shadows a low sun draws out of everything that stands up from the hill: banks, lumps, footprints, the
// ridges the wind has left. The dents' own walls are in SnowValue; these fall across the snow beside them. up: the
// ground's own upward normal. steps: how many spots to look at on the way to the sun, 0 to leave it out, which is what
// slow graphics get. Returns how much sun gets through, 0 to 1.
float LowSun(TEX, float2 xy, float3 up, float2 centre, float3 toSun, float steps)
{
	const float reach = 1024.0 * 0.04, longest = 2.6;
	float2 off = abs(xy - centre) / (reach * 0.5);
	float seen = (1.0 - smoothstep(0.60, 0.92, max(off.x, off.y))) * step(0.5, steps);
	float hidden = 0.0;
	BRANCH if (seen > 0.0)
	{
		float2 way = normalize(toSun.xy);
		// How fast the light climbs above the hill, which itself may fall away toward the sun. Drawn at under half of
		// what is true, because a dent's real shadow is too short to see from the camera.
		float climb = max(0.05, 0.42 * (toSun.z / length(toSun.xy) + dot(up.xy, way) / max(up.z, 0.2)));
		float2 here = TRACK(xy / reach);
		float level = here.x + Carved(TEXARGS, xy) * (1.0 - saturate(here.y * 2.0));
		for (float i = 1.0; i <= steps; i += 1.0)
		{
			float far_ = longest * pow(i / steps, 1.6);
			float2 spot = xy + way * far_, there = TRACK(spot / reach);
			float above = there.x + Carved(TEXARGS, spot) * (1.0 - saturate(there.y * 2.0)) - level - far_ * climb;
			hidden = max(hidden, above / (0.006 + 0.022 * far_)); // the edge softens on the way
		}
	}
	// A dent keeps its own short shadow: this one would fill the whole floor, and the track would be a flat stripe.
	return 1.0 - seen * smoothstep(0.0, 1.0, hidden) * smoothstep(0.03, 0.01, -TRACK(xy / reach).x);
}

// What SnowValue gives, for snow close to a tree or a rock, which hides part of the sky from it. light: from StandingLight.
// The sun's own shadow is dark enough beside it, so there it adds less. It stops short of what Ink draws as solid black.
float Footed(float value, float2 light)
{
	float hid = 1.0 - light.y;
	return max(min(value, 0.40), value - 0.44 * hid * lerp(0.6, 1.0, light.x));
}

// What SnowValue gives, for snow in a standing shadow. The shade already takes it halfway to solid ink, so
// tracks and strokes are drawn more lightly there, or they would run together into blots. open: from StandingLight.
// high: as in SnowValue. There the shadow of a rib is what shows how tall it is, so it is laid on as one dark wash
// that takes in the rib's own far side.
float InShade(float value, float open, float high)
{
	float wash = lerp(1.0, 0.50, smoothstep(0.03, 0.40, 1.0 - open));
	return lerp(value + max(0.8 - value, 0.0) * 0.5 * (1.0 - open), min(value, wash), high);
}
