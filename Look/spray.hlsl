// How one clump of flying snow is painted. Shared like ink.hlsl.
// Most clumps are flecks of white paint. Every fifth is fine snow, and is one flick of a loaded brush: a splash of white,
// of black ink, or of thin wash, thrown the way the snow went. Marks do not fade. They dry away from their thin ends inward.

// Snow that a gust carries has a volume below 0: how wide it is, in mm. Its age goes from 0 to 1. Every second one is
// a glint, one crystal turning in the light, and the rest are soft haze.
bool Blown(float volume) { return volume < 0.0; }
bool Glint(float id) { return fmod(id, 2.0) > 0.5; }
bool Fine(float id) { return fmod(id, 5.0) < 1.0; }
// Atomized snow off a board in the air, a puff of it: see powder.hlsl. It lasts as long as Snow::powderLife.
bool Powder(float volume, float id) { return Fine(id) && volume >= 0.0 && volume < 0.002; }
bool Breath(float volume, float id) { return Fine(id) && volume >= 0.002 && volume < 0.008; }

// The value that Ink sees: 1 is white paint, 0.8 bare paper, less is ink.
float ClumpInk(float volume, float id)
{
	if (Blown(volume)) { return Glint(id) ? 1.0 : fmod(id, 8.0) < 1.0 ? 0.50 : 0.97; }
	if (Powder(volume, id)) { return 0.985; }
	if (Breath(volume, id)) { return 0.62; }
	if (Fine(id)) { float kind = fmod(floor(id / 5.0), 6.0); return kind < 1.0 ? 0.10 : kind < 2.0 ? 0.58 : 1.0; }
	return fmod(id, 7.0) < 1.0 ? 0.08 : 1.0;
}

// volume in litres, age in seconds. Returns length in metres, how much of it has not dried, and column and row in splats.png.
float4 Clump(float volume, float age, float id)
{
	float held = floor(age * 12.0 + fmod(id, 2.0) * 0.5) / 12.0; // redrawn twelve times a second, like the film
	if (Blown(volume))
	{
		if (Glint(id)) { return float4(-0.001 * volume, step(0.62, frac(sin(id * 3.7 + floor(age * 24.0)) * 43.7)) * step(0.05, age), fmod(id, 4.0), 0.0); }
		float kind = fmod(floor(id * 0.5), 6.0); // only the marks that a dry brush drags
		return float4(-0.001 * volume * (0.55 + 1.3 * age), (0.6 + 0.35 * frac(id * 0.309)) * smoothstep(0.0, 0.15, age) * (1.0 - smoothstep(0.3, 1.0, age)), 1.0 + fmod(kind, 3.0) - (kind < 1.0 ? 1.0 : 0.0), kind < 3.0 ? 2.0 : 3.0);
	}
	float pick = Fine(id) ? floor(id / 5.0) : id;
	if (Powder(volume, id))
	{
		// Narrow where it leaves the board. Then it widens, and thins as it does.
		float gone = saturate(age / 1.8);
		return float4((0.34 + 2.3 * pow(gone, 0.75)) * (0.7 + 0.6 * frac(pick * 0.618)), 0.46 * smoothstep(0.0, 0.04, age) * pow(1.0 - gone, 1.6), fmod(pick, 4.0), floor(fmod(pick, 16.0) / 4.0));
	}
	// Loose snow takes up far more room than packed, and spreads as it flies.
	float wide = 0.02 + 0.28 * pow(volume, 0.333), left = 1.0;
	if (Breath(volume, id)) { wide *= (0.7 + held) * (4.0 + 5.0 * held); left = 0.7 * saturate(1.0 - held * 0.9); }
	else if (Fine(id)) { wide *= (3.5 + 7.5 * pow(fmod(pick * 0.618, 1.0), 2.0)) * (0.55 + 1.5 * min(held, 0.5)); left = saturate(1.0 - held * (0.95 + 0.9 * fmod(pick * 0.377, 1.0))); }
	else { wide *= (0.7 + held) * (0.45 + 1.0 * pow(fmod(id * 0.618, 1.0), 4.0)); }
	return float4(wide, left, fmod(pick, 4.0), floor(fmod(pick, 8.0) / 4.0) + (Fine(id) ? 2.0 : 0.0));
}

// How much of a puff is left where it covers the player's rider, who has to stay in sight. aside: how far its middle is from the line between the
// eye and them, along: how far out on that line, far: how far out they are, wide: the puff itself, all in metres. One that only hangs beside them stays.
float PowderClears(float aside, float along, float far_, float wide)
{
	float near_ = far_ / max(along, 0.5); // a puff close to the eye covers more of them
	float over = (aside - 0.28 * wide) * near_;
	return max(smoothstep(0.1, 0.65, over), smoothstep(0.1, 0.9, along - far_)) * 0.97 + 0.03;
}

// How many times longer than wide it is: drawn out along its flight. Below 0 it is turned over.
float ClumpStretch(float volume, float speed, float id)
{
	if (Blown(volume)) { return Glint(id) ? 1.0 : (fmod(id, 4.0) < 1.0 ? 1.0 : -1.0) * (1.7 + 0.16 * min(speed, 10.0)); }
	if (Powder(volume, id)) { return fmod(id, 2.0) < 1.0 ? 1.25 : -1.25; }
	float long_ = Breath(volume, id) ? 1.0 : Fine(id) ? 1.5 + 0.16 * min(speed, 8.0) : 1.2 + 0.35 * min(speed, 6.0);
	return fmod(id, 2.0) < 1.0 ? long_ : -long_;
}

// lasts: from splats.png. left: from Clump. tone: from ClumpInk; two of them are only for haze, which is thin and
// breaks up into dry streaks. Returns how much paint there is here, 0 to 1.
float ClumpPaint(float lasts, float left, float tone)
{
	if (min(abs(tone - 0.97), abs(tone - 0.50)) < 0.01) { return 0.8 * smoothstep(0.0, 0.4, lasts - 0.85 * (1.0 - left)); }
	return smoothstep(0.0, 0.10, lasts - 0.18 - 0.82 * (1.0 - left));
}
