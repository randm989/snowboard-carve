// How one clump of flying snow is painted. Shared like ink.hlsl.
// Most clumps are flecks of white paint. Every fifth is fine snow, and is one flick of a loaded brush: a splash of white,
// of black ink, or of thin wash, thrown the way the snow went. Marks do not fade. They dry away from their thin ends inward.

bool Fine(float id) { return fmod(id, 5.0) < 1.0; }
bool Breath(float volume, float id) { return Fine(id) && volume < 0.008; }

// The value that Ink sees: 1 is white paint, 0.8 bare paper, less is ink.
float ClumpInk(float volume, float id)
{
	if (Breath(volume, id)) { return 0.62; }
	if (Fine(id)) { float kind = fmod(floor(id / 5.0), 6.0); return kind < 1.0 ? 0.10 : kind < 2.0 ? 0.58 : 1.0; }
	return fmod(id, 7.0) < 1.0 ? 0.08 : 1.0;
}

// volume in litres, age in seconds. Returns length in metres, how much of it has not dried, and column and row in splats.png.
float4 Clump(float volume, float age, float id)
{
	float held = floor(age * 12.0 + fmod(id, 2.0) * 0.5) / 12.0; // redrawn twelve times a second, like the film
	float pick = Fine(id) ? floor(id / 5.0) : id;
	// Loose snow takes up far more room than packed, and spreads as it flies.
	float wide = 0.02 + 0.28 * pow(volume, 0.333), left = 1.0;
	if (Breath(volume, id)) { wide *= (0.7 + held) * (4.0 + 5.0 * held); left = 0.7 * saturate(1.0 - held * 0.9); }
	else if (Fine(id)) { wide *= (3.5 + 7.5 * pow(fmod(pick * 0.618, 1.0), 2.0)) * (0.55 + 1.5 * min(held, 0.5)); left = saturate(1.0 - held * (0.95 + 0.9 * fmod(pick * 0.377, 1.0))); }
	else { wide *= (0.7 + held) * (0.45 + 1.0 * pow(fmod(id * 0.618, 1.0), 4.0)); }
	return float4(wide, left, fmod(pick, 4.0), floor(fmod(pick, 8.0) / 4.0) + (Fine(id) ? 2.0 : 0.0));
}

// How many times longer than wide it is: drawn out along its flight. Below 0 it is turned over.
float ClumpStretch(float volume, float speed, float id)
{
	float long_ = Breath(volume, id) ? 1.0 : Fine(id) ? 1.5 + 0.16 * min(speed, 8.0) : 1.2 + 0.35 * min(speed, 6.0);
	return fmod(id, 2.0) < 1.0 ? long_ : -long_;
}

// lasts: from splats.png. left: from Clump. Returns whether there is paint here, 0 to 1.
float ClumpPaint(float lasts, float left) { return smoothstep(0.0, 0.10, lasts - 0.18 - 0.82 * (1.0 - left)); }
