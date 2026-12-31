// What is painted on the boards of BoardSim/core/Boards.h, so that each is known from behind at a glance. The browser
// page and Unreal compile this same text, after caked.hlsl, whose lumps it borrows. at: a place on the rest pose, in
// metres, x toward the nose. The first board stays as the model is painted. The arch is that of the model:
// BoardSim/core/RiderPose.h has its numbers.

float DeckUp(float3 at) // how high above the base, 0 on it and 0.0105 on top
{
	float a = abs(at.x), out_ = a / 0.59;
	float tip = 0.095 * pow(max(0.0, a - 0.57) / 0.215, 1.75);
	return at.z - (a < 0.59 ? 0.015 * (1.0 - out_ * out_) + 0.0015 * pow(out_, 8.0) : tip);
}

float3 DeckPaint(float3 at, float which, float3 painted)
{
	float up = DeckUp(at);
	if (which < 0.5 || up > 0.017 || at.z > 0.125) { return painted; }
	float3 ink = float3(0.055, 0.055, 0.062), paper = float3(0.80, 0.745, 0.655);
	float drag = CakedLumps(float3(at.x * 7.0, at.y * 90.0, which * 5.0)) - 0.5; // a brush pulled from end to end
	float reach = abs(at.x), pale = 0.0;
	if (which < 1.5) // soft: bare, with drops of ink that grow toward the ends
	{
		float drops = CakedLumps(float3(at.xy * 17.0, 2.5));
		pale = 1.0 - smoothstep(0.0, 0.05, drops - 0.76 + 0.22 * smoothstep(0.30, 0.75, reach));
	}
	else if (which < 2.5) // stiff: black, and one straight stripe from end to end
	{
		pale = 1.0 - smoothstep(0.0, 0.004, abs(at.y) - 0.042 + 0.010 * drag);
	}
	else if (which < 3.5) // wide: both ends bare with a band round them
	{
		float edge = reach + 0.05 * drag;
		pale = smoothstep(0.0, 0.012, edge - 0.44) * (1.0 - smoothstep(0.0, 0.010, 0.028 - abs(edge - 0.575)));
	}
	else // race: black, with a chequered tail, and arrows that say which way it goes
	{
		float2 cell = float2(at.x + 0.004 * drag, at.y + 0.003 * drag) / 0.047;
		float chequer = abs(floor(cell.x) + floor(cell.y) - 2.0 * floor((floor(cell.x) + floor(cell.y)) / 2.0));
		float arrow = frac((at.x + 1.1 * abs(at.y)) / 0.115);
		pale = at.x < -0.33 ? chequer : at.x > 0.36 ? step(0.5, arrow) : 0.0;
	}
	if (up < 0.004) { pale = 1.0 - pale; } // the base the other way round, for when it shows
	else if (up < 0.008) { pale = which < 1.5 ? 0.0 : 1.0; } // the rim stands out from the top
	pale = lerp(pale, 1.0 - pale, 0.45 * smoothstep(0.22, 0.34, drag)); // where the brush ran dry
	return lerp(ink, paper, pale);
}
