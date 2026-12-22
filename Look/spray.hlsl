// How one clump of flying snow is painted. Shared like ink.hlsl.
// Most clumps are white paint. Every sixth is an ink droplet and every ninth a soft puff of wash.

float ClumpInk(float id) { return fmod(id, 9.0) < 1.0 ? 0.42 : fmod(id, 6.0) < 1.0 ? 0.08 : 1.0; }

// volume in litres, age in seconds. Returns width in metres, opacity, and column and row in splats.png.
float4 Clump(float volume, float age, float id)
{
	bool puff = fmod(id, 9.0) < 1.0, drop = !puff && fmod(id, 6.0) < 1.0;
	// Loose snow takes up far more room than packed, and spreads as it flies.
	float wide = (0.025 + 0.20 * pow(volume, 0.333)) * (0.7 + age) * (puff ? 3.2 : drop ? 0.8 : 1.0);
	float solid = puff ? 0.5 * saturate(1.0 - age * 1.4) : 1.0;
	return float4(wide, solid, fmod(id, 4.0), floor(fmod(id, 8.0) / 4.0) + (puff || drop ? 2.0 : 0.0));
}
