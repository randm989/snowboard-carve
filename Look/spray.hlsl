// How one clump of flying snow is painted. Shared like ink.hlsl.
// Most clumps are flecks of white paint. Every fifth is the fine snow that hangs, a soft wash of white
// with a little shade in it, and some of the rest are ink droplets.

float ClumpInk(float id) { return fmod(id, 5.0) < 1.0 ? (fmod(id, 3.0) < 1.0 ? 0.50 : 1.0) : fmod(id, 7.0) < 1.0 ? 0.08 : 1.0; }

// volume in litres, age in seconds. Returns length in metres, opacity, and column and row in splats.png.
float4 Clump(float volume, float age, float id)
{
	bool mist = fmod(id, 5.0) < 1.0, drop = !mist && fmod(id, 7.0) < 1.0;
	// Loose snow takes up far more room than packed, and spreads as it flies.
	float wide = (0.02 + 0.28 * pow(volume, 0.333)) * (0.7 + age) * (mist ? 4.0 + 5.0 * age : drop ? 0.7 : 1.0);
	float solid = mist ? 0.30 * saturate(1.0 - age * 0.9) : 1.0;
	return float4(wide, solid, fmod(id, 4.0), floor(fmod(id, 8.0) / 4.0) + (mist || drop ? 2.0 : 0.0));
}

// How many times longer than wide it is: a flick of the brush along its flight.
float ClumpStretch(float speed, float id) { return 1.0 + (fmod(id, 5.0) < 1.0 ? 0.25 : 0.55) * min(speed, 6.0); }
