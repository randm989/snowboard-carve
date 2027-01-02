# Builds the ink materials in Content/Look from the shader text beside this file, and imports the
# models from SourceArt into Content/Models. Run it again after changing any of them:
#   UnrealEditor-Cmd.exe SnowboardCarve.uproject -run=pythonscript -script="<full path>/Look/make_look.py" -AllowCommandletRendering
import glob
import os
import re
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
HOME = "/Game/Look"
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
# The older importers. The newer ones write the full path on this PC into every asset, and the
# repository is public. They also take no notice of FbxImportUI.
for kind in ("PNG", "FBX"):
    unreal.SystemLibrary.execute_console_command(None, f"Interchange.FeatureFlags.Import.{kind} 0")


def text(name):
    with open(os.path.join(HERE, name), encoding="utf-8") as f:
        return f.read()


def bring(file, home, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=home, destination_name=name, automated=True, replace_existing=True, save=False, options=options).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    made = unreal.load_asset(f"{home}/{name}")
    if not made:
        raise RuntimeError(f"could not import {file}")
    return made


def picture(file, home, name, compression, **settings):
    made = bring(file, home, name)
    made.set_editor_property("compression_settings", compression)
    made.set_editor_property("srgb", False)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(made)
    return made


def material(name, **settings):
    path = f"{HOME}/{name}"
    made = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, HOME, unreal.Material, unreal.MaterialFactoryNew())
    edit.delete_all_material_expressions(made)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    return made


def node(owner, kind, **settings):
    made = edit.create_material_expression(owner, getattr(unreal, "MaterialExpression" + kind), -600, 0)
    for key, value in settings.items():
        made.set_editor_property(key, value)
    return made


def shader(owner, code, output, **inputs):
    """A Custom node running code, with a node wired to each named input."""
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    made = node(owner, "Custom", code=code, output_type=output, inputs=pins)
    for name, source in inputs.items():
        out = ""
        if isinstance(source, tuple):
            source, out = source
        if not edit.connect_material_expressions(source, out, made, name):
            raise RuntimeError(f"could not wire {name}")
    return made


def finish(owner):
    edit.recompile_material(owner)
    unreal.EditorAssetLibrary.save_loaded_asset(owner)


F1, F2, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT2, unreal.CustomMaterialOutputType.CMOT_FLOAT3
LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
P = unreal.MaterialProperty
RAW = unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP
noise = picture(os.path.join(HERE, "noise.png"), HOME, "T_Noise", RAW)
# The brush marks painted for the game are kept out of the repository with the models. Without them it uses plainer ones.
BRUSH = os.path.join(HERE, "..", "SourceArt", "brush")
own = os.path.exists(os.path.join(BRUSH, "splats.png")) and os.path.exists(os.path.join(BRUSH, "bristles.png"))
if not own:
    unreal.log_warning("SourceArt/brush is missing: the flying snow and the tracks get plainer brush marks. Fetch the newest SourceArt.zip.")
MARKS = dict(mip_gen_settings=unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
splats = picture(os.path.join(BRUSH if own else HERE, "splats.png"), "/Game/Models" if own else HOME, "T_Splats", RAW, **MARKS)
bristles = picture(os.path.join(BRUSH if own else HERE, "bristles.png"), "/Game/Models" if own else HOME, "T_Bristles", RAW, **MARKS)
# The menus and gauges, uncompressed. The smaller copies keep small letters smooth. Always all in
# memory, because the engine does not know how large the canvas draws it.
picture(os.path.join(HERE, "ui.png"), HOME, "T_Ui", unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
        filter=unreal.TextureFilter.TF_TRILINEAR, never_stream=True)

# ---------- the ink pass, in place of the tonemapper so that picture values stay exactly as lit
ink = material("M_Ink", material_domain=unreal.MaterialDomain.MD_POST_PROCESS, blendable_location=unreal.BlendableLocation.BL_REPLACING_TONEMAPPER)
INK = """
#undef TEX
#undef TEXARGS
#undef NOISE
#undef SCENE
#undef DEPTH
#define TEX Texture2D noiseT, SamplerState noiseS
#define TEXARGS noiseT, noiseS
#define NOISE(u) noiseT.SampleLevel(noiseS, u, 0)
#define SCENE(u) Scene(u)
#define DEPTH(u) Depth(u)
struct FInk
{
	float gain;
	float Depth(float2 u) { u = clamp(u, 0.0005, 0.9995); return min(SceneTextureLookup(ViewportUVToSceneTextureUV(u, PPI_SceneDepth), PPI_SceneDepth, false).r / 100.0, 6000.0); }
	// Where there is nothing, there is bare paper. Flying snow leaves no depth, so against the sky it is laid on that paper here: M_Spray
	// says in blue how much of it is covered. Falling snow is white, and its own blue does as well.
	float3 Scene(float2 u)
	{
		u = clamp(u, 0.0005, 0.9995);
		float3 c = SceneTextureLookup(ViewportUVToSceneTextureUV(u, PPI_PostProcessInput0), PPI_PostProcessInput0, true).rgb * gain;
		float mark = c.r + 0.8 * (1.0 - saturate(c.b));
		return Depth(u) > 5900.0 ? float3(mark, mark, mark) : c;
	}
	bool Marked(float2 u, float Mark) { u = clamp(u, 0.0005, 0.9995); return abs(SceneTextureLookup(ViewportUVToSceneTextureUV(u, PPI_CustomStencil), PPI_CustomStencil, false).r - Mark) < 0.5 && SceneTextureLookup(ViewportUVToSceneTextureUV(u, PPI_CustomDepth), PPI_CustomDepth, false).r / 100.0 < Depth(u) + 0.004; }
""" + text("sky.hlsl") + text("ink.hlsl") + text("real.hlsl") + """
};
FInk K;
K.gain = Gain;
float2 at = GetViewportUV(Parameters);
// Check shows the picture before it is inked, for setting the light: bare snow should read 0.8.
if (Check > 0.5) { return K.Scene(at); }
// The way this pixel looks, from its place on the screen. The world's axes are the simulation's.
float3 dir = normalize(mul(float4(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0, 1.0, 0.0), View.ScreenToTranslatedWorld).xyz);
dir += 2.0 * cross(Lies.xyz, cross(Lies.xyz, dir) + Lies.w * dir); // the sky stays where it is when the land leans
float3 drawn = K.Ink(Noise, NoiseSampler, at, View.ViewSizeAndInvSize.zw, Seconds, dir, ToSun, Mist, Wash, Night, Turned, Fall, View.ViewForward, float4(Place, PlaceSize), Beckon);
// The stone in the cabin, and what it stands on: not ink while they are what they are (BoardSim/core/Gem.h). Nowhere else.
[branch] if (Stone.w > 0.0 || Room.x > 0.0 || Stand.w > 0.0 || Room.w > 0.0)
{
	float3 ahead = mul(float4(0.0, 0.0, 1.0, 0.0), View.ScreenToTranslatedWorld).xyz, across = mul(float4(1.0, 0.0, 0.0, 0.0), View.ScreenToTranslatedWorld).xyz, down = -mul(float4(0.0, 1.0, 0.0, 0.0), View.ScreenToTranslatedWorld).xyz;
	float3 view = ahead + (at.x * 2.0 - 1.0) * across + (at.y * 2.0 - 1.0) * down, eye = Eye / 100.0;
	float real = 0.0;
	if (K.Marked(at, 1.0)) { real = 1.0; } // the stone, wherever nothing is in front of it
	else if (K.Marked(at, 2.0)) { real = K.Reality(Noise, NoiseSampler, view * K.Depth(at) + eye - Stand.xyz, Stand.w); }
	drawn = K.Shine(Noise, NoiseSampler, at, View.ViewSizeAndInvSize.zw, drawn, K.Scene(at), real, normalize(view), ahead, across, down, float4(Stone.xyz - eye, Stone.w), Room.x, Room.yz, Room.w, Seconds,
		float4(Near0.xyz - eye, Near0.w), float4(Near1.xyz - eye, Near1.w), float4(Near2.xyz - eye, Near2.w), float4(Near3.xyz - eye, Near3.w), float4(Near4.xyz - eye, Near4.w), float4(Near5.xyz - eye, Near5.w), eye);
}
return drawn;
"""
out = shader(ink, INK, F3,
             Noise=node(ink, "TextureObjectParameter", parameter_name="Noise", texture=noise, sampler_type=LINEAR),
             Seconds=node(ink, "Time"),
             Gain=node(ink, "ScalarParameter", parameter_name="Gain", default_value=1.0),
             Check=node(ink, "ScalarParameter", parameter_name="Check", default_value=0.0),
             ToSun=node(ink, "VectorParameter", parameter_name="ToSun", default_value=unreal.LinearColor(0.64, -0.71, 0.29, 0)),
             Mist=node(ink, "ScalarParameter", parameter_name="Mist", default_value=0.25),
             Wash=node(ink, "ScalarParameter", parameter_name="Wash", default_value=0.25),
             Night=node(ink, "ScalarParameter", parameter_name="Night", default_value=0.0),
             Turned=node(ink, "ScalarParameter", parameter_name="Turned", default_value=0.0),
             Fall=node(ink, "ScalarParameter", parameter_name="Fall", default_value=0.15),
             # How the land under the rider has turned, as a quaternion, where it folds. All 0 is not at all.
             Lies=(node(ink, "VectorParameter", parameter_name="Lies", default_value=unreal.LinearColor(0, 0, 0, 0)), "RGBA"),
             # A place worth finding, from the eye in metres. AScenery moves it.
             Place=node(ink, "VectorParameter", parameter_name="Place", default_value=unreal.LinearColor(0, 0, 0, 0)),
             PlaceSize=node(ink, "ScalarParameter", parameter_name="PlaceSize", default_value=1.0),
             Beckon=node(ink, "ScalarParameter", parameter_name="Beckon", default_value=0.0),
             # The stone and how strongly it shines, where its stand is not ink and how far round, and who stands in the light, all in
             # metres. Room: how dark it is in there, the way the front of the cabin looks, and 1 while the stone can be seen. AScenery sets them.
             Eye=node(ink, "CameraPositionWS"),
             **{name: (node(ink, "VectorParameter", parameter_name=name, default_value=unreal.LinearColor(0, 0, 0, 0)), "RGBA") for name in ["Stone", "Stand", "Room"] + [f"Near{k}" for k in range(6)]},
             Marks=(node(ink, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_STENCIL), "Color"),
             MarksFar=(node(ink, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_CUSTOM_DEPTH), "Color"),
             # Wired only so that the material is given these pictures to read.
             Picture=(node(ink, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), "Color"),
             Far=(node(ink, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH), "Color"))
edit.connect_material_property(out, "", P.MP_EMISSIVE_COLOR)
finish(ink)

# DrawnIn to DrawnIn3 in the collection say which trees are drawn thin, so that the rider behind them shows, and how thin. As many as RideCamera::thinMost.
THINNED = ["DrawnIn", "DrawnIn1", "DrawnIn2", "DrawnIn3"]
shared_path = HOME + "/PC_Look"
if unreal.EditorAssetLibrary.does_asset_exist(shared_path):
    shared = unreal.load_asset(shared_path)
else:
    shared = tools.create_asset("PC_Look", HOME, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    drawn = unreal.CollectionVectorParameter()
    drawn.set_editor_property("parameter_name", "DrawnIn")
    drawn.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
    shared.set_editor_property("vector_parameters", [drawn])
    unreal.EditorAssetLibrary.save_loaded_asset(shared)
known = list(shared.get_editor_property("vector_parameters"))
if not any(str(one.get_editor_property("parameter_name")) == "Rimed" for one in known):  # 1 where the trees near the summit are frosted
    rimed = unreal.CollectionVectorParameter()
    rimed.set_editor_property("parameter_name", "Rimed")
    rimed.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
    shared.set_editor_property("vector_parameters", known + [rimed])
    unreal.EditorAssetLibrary.save_loaded_asset(shared)

# Shaken0 to Shaken7: the trees that sway in a gust. Where they stand in cm, then how far they lean, as in BoardSim/core/Gusts.h.
known = list(shared.get_editor_property("vector_parameters"))
if not any(str(one.get_editor_property("parameter_name")) == "Shaken0" for one in known):
    for k in range(8):
        sways = unreal.CollectionVectorParameter()
        sways.set_editor_property("parameter_name", f"Shaken{k}")
        sways.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        known.append(sways)
    shared.set_editor_property("vector_parameters", known)
    unreal.EditorAssetLibrary.save_loaded_asset(shared)

# Bent0 to Bent7: the trees that fold. Where they stand in cm, how far over they are, and from how many metres up, as in BoardSim/core/Snaps.h.
known = list(shared.get_editor_property("vector_parameters"))
if not any(str(one.get_editor_property("parameter_name")) == "Bent0" for one in known):
    for k in range(8):
        bends = unreal.CollectionVectorParameter()
        bends.set_editor_property("parameter_name", f"Bent{k}")
        bends.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        known.append(bends)
    shared.set_editor_property("vector_parameters", known)
    unreal.EditorAssetLibrary.save_loaded_asset(shared)

# Land that folds (BoardSim/core/Fold.h): Folds is 1 and Layout::seaWash more on a level where any land moves, with how far heaves reach
# next to it, then come its rows, WIDE each. A material reads them
# straight out of the collection's memory, which holds four numbers for each vector parameter in their order here, after the single
# ones. That works only while a material uses no other collection.
ROWS = int(re.search(r"count = (\d+)", text(os.path.join("..", "BoardSim", "core", "Fold.h"))).group(1))
WIDE = int(re.search(r"numbers = (\d+)", text(os.path.join("..", "BoardSim", "core", "Fold.h"))).group(1)) // 4
known = list(shared.get_editor_property("vector_parameters"))
rows = [one for one in known if re.fullmatch(r"Fold\d+", str(one.get_editor_property("parameter_name")))]
if len(rows) != ROWS * WIDE:  # made for rows of another size, and they have to stand together
    known = [one for one in known if one not in rows]
names = [str(one.get_editor_property("parameter_name")) for one in known]
for name in ["Folds"] + [f"Fold{k}" for k in range(ROWS * WIDE)] + THINNED:
    if name not in names:
        one = unreal.CollectionVectorParameter()
        one.set_editor_property("parameter_name", name)
        one.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        known.append(one)
        names.append(name)
shared.set_editor_property("vector_parameters", known)
unreal.EditorAssetLibrary.save_loaded_asset(shared)
FOLD_FROM = (len(shared.get_editor_property("scalar_parameters")) + 3) // 4 + names.index("Fold0")
FOLD = f"#undef FOLD\n#define FOLD(row, k) MaterialCollection0.Vectors[{FOLD_FROM} + (row) * {WIDE} + (k)]\nstruct FFold\n{{\n" + text("fold.hlsl") + "\n};\nFFold K;\n"


def folded(owner, moved=None):
    """Sets where a material's corners are drawn: moved by `moved`, then bent with the land. Shadows are cast by the land at rest."""
    spot = node(owner, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    moved = moved or node(owner, "Constant3Vector", constant=unreal.LinearColor(0, 0, 0, 0))
    edit.connect_material_property(shader(owner, FOLD + """
#if !SHADOW_DEPTH_SHADER
if (Folds.x > 0.5) { return K.Folded((Spot + Moved) / 100.0, float3(0.0, 0.0, 0.0), 0.0, Folds.y) * 100.0 - Spot; }
#endif
return Moved;""", F3, Spot=spot, Moved=moved, Folds=node(owner, "CollectionParameter", collection=shared, parameter_name="Folds")), "", P.MP_WORLD_POSITION_OFFSET)


def shaded(owner):
    """How light the land is where it has folded, 1 where it has not."""
    spot = node(owner, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    across = node(owner, "VertexInterpolator")
    edit.connect_material_expressions(shader(owner, FOLD + "return Folds.x > 0.5 ? K.FoldShade(K.Folded(Spot / 100.0, float3(0.0, 0.0, 1.0), 1.0, Folds.y).z) : 1.0;", F1,
                                             Spot=spot, Folds=node(owner, "CollectionParameter", collection=shared, parameter_name="Folds")), "", across, "")
    return across


def waved(owner):
    """How much of a wave's near side the snow is, on a hill that turns into a sea."""
    spot = node(owner, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    across = node(owner, "VertexInterpolator")
    edit.connect_material_expressions(shader(owner, FOLD + "return Folds.w > 0.0 ? K.FoldSea(Spot.x / 100.0, K.Folded(Spot / 100.0, normalize(Up), 1.0, Folds.y), Folds.z, Folds.w) * (Folds.x - 1.0) : 0.0;", F1,
                                             Spot=spot, Up=node(owner, "VertexNormalWS"), Folds=(node(owner, "CollectionParameter", collection=shared, parameter_name="Folds"), "")), "", across, "")
    return across


# ---------- snow: SnowValue as its colour, lit by the sun for shadows. Vertex colour red is ice, green marks a shape standing on the hill, or below 0.4 how grey the snow is, blue is snow packed by riders, alpha is how firm it is.
snow = material("M_Snow", blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True)
where = node(snow, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
grain = node(snow, "TextureObjectParameter", parameter_name="Noise", texture=noise, sampler_type=LINEAR)
track = node(snow, "TextureObjectParameter", parameter_name="Track", texture=noise, sampler_type=LINEAR)
standing = node(snow, "TextureObjectParameter", parameter_name="Standing", texture=noise, sampler_type=LINEAR)
strokes = node(snow, "TextureObjectParameter", parameter_name="Bristles", texture=bristles, sampler_type=LINEAR)
centre = node(snow, "VectorParameter", parameter_name="Centre")
colour = node(snow, "VertexColor")
SNOW = """
#undef TEX
#undef TEXARGS
#undef WASH
#undef WASHED
#undef BARE
#undef TRACK
#undef SHADE
#undef GRIT
#undef BRISTLES
#undef BRANCH
#define BRANCH [branch]
#define TEX Texture2D noiseT, SamplerState noiseS, Texture2D trackT, SamplerState trackS, Texture2D shadeT, SamplerState shadeS, Texture2D brushT, SamplerState brushS
#define TEXARGS noiseT, noiseS, trackT, trackS, shadeT, shadeS, brushT, brushS
#define WASH(u) noiseT.Sample(noiseS, u)
#define WASHED(u, x, y) noiseT.SampleGrad(noiseS, u, x, y)
#define BARE(u) noiseT.SampleLevel(noiseS, u, 0)
#define TRACK(u) trackT.SampleLevel(trackS, u, 0).rg
#define SHADE(u) shadeT.Sample(shadeS, u).rg
#define GRIT(u, l) noiseT.SampleLevel(noiseS, u, l).b
#define BRISTLES(u, x, y) brushT.SampleGrad(brushS, u, x, y).r
struct FSnow
{
""" + text("snow.hlsl") + text("worn.hlsl") + text("groom.hlsl") + """
};
FSnow K;
K.Eye = (Camera - Where) / 100.0;
float3 up = normalize(Up);
// A bank that faces the sun gets no lighter than its own colour, or it would burn out to white paint.
// Standing shadows take away only the sun's share, and the engine knows nothing of them. So they darken
// the colour, which takes the sun away and lets a live shadow add nothing on top, and the sky light
// that this loses is given back as a glow.
float direct = max(0.0, dot(up, Sun)), lit = direct + Shade;
// A wall that faces the sun, like one side of a halfpipe, loses more with the sun than flat snow does, and its shadows would turn
// black. So there the sky gets as large a share of the light as it has on the flat. glow: that share, sun: what is left of direct.
float glow = lerp(Shade, max(Shade, lit * Shade / max(0.01, Sun.z + Shade)), smoothstep(0.15, 0.50, 1.0 - up.z)), sun = lit - glow, part = sun / max(0.05, direct);
float low = K.LowSun(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, Where.xy / 100.0, up, Centre.xy, normalize(Sun), Steps);
float2 standing = K.StandingLight(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, Where.xy / 100.0, float4(StandingFrom.xy, StandingScale.xy));
float open = standing.x;
float value = K.SnowValue(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, Where.xy / 100.0, up, Centre.xy, Ice, Shape < 0.5 ? saturate(Shape * 2.55) : 0.0, Firm * Grain, normalize(Sun), Seconds, OldTracks, High, Board.xy);
value = K.Swell(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, value, Where.xy / 100.0, Sea);
if (OldTracks < 0.5) // the open mountain, whose groomed runs the snowcats comb
{
	value = K.Corduroy(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, value, Where.xy / 100.0, float4(Across.x + Across.y, Share.x, Along.x, Share.y), Evening.xy, distance(Where.xy / 100.0, Centre.xy));
}
float clean = value;
[branch] if (Feet > 0.5) { value = K.Footed(value, standing); }
value = K.InShade(value, open, High);
float tone = value * min(1.0, lit) * (sun * open * low + glow) / max(0.01, lit); // as it will look
float plain = value * min(1.0, lit) / max(0.01, lit), paint = plain * (1.0 - K.WornInk(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, Worn, Where.xy / 100.0, tone));
// The live shadow of a tree may fall here too, which this can't know. Snow that is only lit by the sky takes less of that ink,
// or it would turn black there. So the sun's share is made smaller by the difference, and the glow makes up for it.
float dimmed = max(paint, plain * (1.0 - K.WornInk(Noise, NoiseSampler, Track, TrackSampler, Standing, StandingSampler, Bristles, BristlesSampler, Worn, Where.xy / 100.0, plain * glow)));
float sunny = max(0.0, paint * open * low * part - (dimmed - paint) * glow / max(0.05, direct));
float lamp = max(K.Lamplight(Where.xy / 100.0, Lamp0), max(K.Lamplight(Where.xy / 100.0, Lamp1), K.Lamplight(Where.xy / 100.0, Lamp2)));
// The engine does not light the snow with the cats' lamps, so what they add glows by itself.
return float3(sunny, dimmed * glow - sunny * Shade + max(0.0, clean * 1.18 - paint * lit) * lamp, lamp);
"""
value = shader(snow, SNOW, F3, Noise=grain, Track=track, Standing=standing, Bristles=strokes, Where=where, Camera=node(snow, "CameraPositionWS"), StandingFrom=node(snow, "VectorParameter", parameter_name="StandingFrom"),
               StandingScale=node(snow, "VectorParameter", parameter_name="StandingScale"), Up=node(snow, "VertexNormalWS"), Sea=waved(snow), Centre=centre, Board=node(snow, "VectorParameter", parameter_name="Board"), Ice=(colour, "R"), Shape=(colour, "G"), Worn=(colour, "B"), Firm=(colour, "A"), Grain=node(snow, "ScalarParameter", parameter_name="Grain", default_value=1.0), Feet=node(snow, "ScalarParameter", parameter_name="Feet", default_value=1.0), # only RideMeasure.cpp sets these two
               Seconds=node(snow, "Time"), OldTracks=node(snow, "ScalarParameter", parameter_name="OldTracks", default_value=1.0), High=node(snow, "ScalarParameter", parameter_name="High", default_value=0.0),
               Sun=node(snow, "VectorParameter", parameter_name="Sun"), Shade=node(snow, "ScalarParameter", parameter_name="Shade", default_value=0.5),
               Across=node(snow, "TextureCoordinate", coordinate_index=0), Share=node(snow, "TextureCoordinate", coordinate_index=1), Along=node(snow, "TextureCoordinate", coordinate_index=2), # as in GroomedBeds.h
               Evening=node(snow, "VectorParameter", parameter_name="Evening"), **{f"Lamp{i}": (node(snow, "VectorParameter", parameter_name=f"Lamp{i}"), "RGBA") for i in range(3)},
               Steps=node(snow, "ScalarParameter", parameter_name="Steps", default_value=0.0)) # long shadows on the snow: how many spots to look at, 0 for none
dim = shaded(snow)
TINT = "return Dim * %s * lerp(float3(1.0, 1.0, 1.0), float3(1.0, 0.96, 0.70), Both.z);"  # LampTint in groom.hlsl
edit.connect_material_property(shader(snow, TINT % "Both.x", F3, Both=value, Dim=dim), "", P.MP_BASE_COLOR)
edit.connect_material_property(shader(snow, TINT % "Both.y", F3, Both=value, Dim=dim), "", P.MP_EMISSIVE_COLOR)
edit.connect_material_property(node(snow, "Constant", r=0.0), "", P.MP_SPECULAR)
edit.connect_material_property(node(snow, "Constant", r=1.0), "", P.MP_ROUGHNESS)
# Hole is where the fine patch lies: centre in metres, then half its size, or 0 for no hole.
hole = shader(snow, "float2 off = abs(Where.xy / 100.0 - Hole.xy); return (Shape < 0.5 && max(off.x, off.y) < Hole.z) ? 0.0 : 1.0;", F1,
              Where=where, Hole=node(snow, "VectorParameter", parameter_name="Hole"), Shape=(colour, "G"))
edit.connect_material_property(hole, "", P.MP_OPACITY_MASK)
bend = shader(snow, "float2 off = abs(Where.xy / 100.0 - Middle.xy); return float3(0.0, 0.0, Fine * 100.0 * Track.SampleLevel(TrackSampler, Where.xy / 4096.0, 0).r * smoothstep(3.4, 2.4, max(off.x, off.y)));", F3,
              Where=where, Middle=node(snow, "VectorParameter", parameter_name="Middle"), Track=track, Fine=node(snow, "ScalarParameter", parameter_name="Fine", default_value=0.0))
folded(snow, bend)
finish(snow)

# ---------- flying snow: vertex colour red is the paint, alpha how much of the mark has not dried away
spray = material("M_Spray", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
colour = node(spray, "VertexColor")
blot = node(spray, "TextureSample", texture=splats, sampler_type=LINEAR)
# Against the sky it can't be told how much of a see-through mark there is, as the engine has black there. So there, and only there, blue is 1: what
# M_Ink finds of it is how much of the paper is covered.
edit.connect_material_property(shader(spray, "return float3(Tone, Tone, Far > 590000.0 ? 1.0 : Tone);", F3, Tone=(colour, "R"), Far=node(spray, "SceneDepth")), "", P.MP_EMISSIVE_COLOR)
solid = shader(spray, "struct FSpray\n{\n" + text("spray.hlsl") + text("powder.hlsl") + "\n};\nFSpray K;\nreturn K.IsPowder(Tone) ? K.PowderPaint(At, Left) : K.ClumpPaint(Mark, Left, Tone);", F1,
               Mark=(blot, "R"), Left=(colour, "A"), Tone=(colour, "R"), At=node(spray, "TextureCoordinate"))
edit.connect_material_property(solid, "", P.MP_OPACITY)
folded(spray)
finish(spray)

# ---------- falling snow: a quad a flake. The first UV is the corner, the second the flake's number and share of the count.
flakes = material("M_Flakes", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
FLAKES = """
struct FFlakes
{
""" + text("flakes.hlsl") + """
};
FFlakes K;
float id = round(Number.x);
float3 from = K.FlakeFrom(id, Eye, Seconds), drift = K.FlakeDrift(id, EyeSpeed, Pace);
float4 look = K.FlakeLook(id, Number.y, Snowfall, length(drift), length(from), Pace);
"""
where = node(flakes, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
corner, number = node(flakes, "TextureCoordinate", coordinate_index=0), node(flakes, "TextureCoordinate", coordinate_index=1)
flake = dict(Number=number, Eye=node(flakes, "VectorParameter", parameter_name="Eye"), EyeSpeed=node(flakes, "VectorParameter", parameter_name="EyeSpeed"),
             # A clock of its own, which stands still where time does: BoardSim/core/Stillness.h.
             Seconds=node(flakes, "ScalarParameter", parameter_name="Clock", default_value=0.0), Pace=node(flakes, "ScalarParameter", parameter_name="Pace", default_value=1.0), Snowfall=node(flakes, "ScalarParameter", parameter_name="Snowfall", default_value=0.0))
moved = shader(flakes, FLAKES + """
float3 toward = normalize(from);
float3 along = normalize(drift - toward * dot(drift, toward) + float3(0.0, 0.0, 0.0001));
float wide = look.w > 0.01 ? max(look.x, length(from) * 0.0025) * 50.0 : 0.0; // never thinner than a pixel or two
return (Eye + from) * 100.0 + (along * Corner.x * look.y + cross(toward, along) * Corner.y) * wide - Where;
""", F3, Corner=corner, Where=where, **flake)
edit.connect_material_property(moved, "", P.MP_WORLD_POSITION_OFFSET)
edit.connect_material_property(shader(flakes, FLAKES + "return look.z;", F1, **flake), "", P.MP_EMISSIVE_COLOR)
edit.connect_material_property(shader(flakes, FLAKES + "return look.w * smoothstep(1.0, 0.6, length(Corner));", F1, Corner=corner, **flake), "", P.MP_OPACITY)
finish(flakes)

# ---------- the stone in the cabin and what it stands on, which are not ink: Look/real.hlsl. They give the light that comes from
# them as it is, and M_Ink leaves it so. Metres on the simulation's axes, as everywhere there.
REAL = """
#undef TEX
#undef TEXARGS
#undef NOISE
#undef DEPTH
#define TEX Texture2D noiseT, SamplerState noiseS
#define TEXARGS noiseT, noiseS
#define NOISE(u) noiseT.SampleLevel(noiseS, u, 0)
#define DEPTH(u) 1.0
struct FReal
{
""" + text("real.hlsl") + """
};
FReal K;
float3 p = Where / 100.0, d = normalize(Where - Eye), n = normalize(Up);
"""


def real(owner, code, **inputs):
    out = shader(owner, REAL + code, F3, Where=node(owner, "WorldPosition"), Eye=node(owner, "CameraPositionWS"), Up=node(owner, "VertexNormalWS"), Seconds=node(owner, "Time"),
                 Noise=node(owner, "TextureObjectParameter", parameter_name="Noise", texture=noise, sampler_type=LINEAR),
                 **{name: (node(owner, "VectorParameter", parameter_name=name, default_value=unreal.LinearColor(0, 0, 0, 0)), "RGBA") for name in ("Stone", "Stand")}, **inputs)
    edit.connect_material_property(out, "", P.MP_EMISSIVE_COLOR)
    finish(owner)


gem = material("M_Gem", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
real(gem, "return K.GemColour(p - Stone.xyz, n, d, Stone.w, Seconds, Turned, Outside);",
     Outside=node(gem, "ScalarParameter", parameter_name="Outside", default_value=0.0), Turned=node(gem, "ScalarParameter", parameter_name="Turned", default_value=0.0))
stone = material("M_Stand", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
real(stone, """
float3 paint = pow(Color, 2.2), bump = Bumps * 2.0 - 1.0;
bump.y = -bump.y;
float3 bent = K.Bumped(n, bump, ddx(p), ddy(p), ddx(Spot), ddy(Spot));
float k = K.Reality(Noise, NoiseSampler, p - Stand.xyz, Stand.w);
float3 inked = K.StoneInk(normalize(lerp(n, bent, 0.6)), paint);
if (k <= 0.0) { return inked; }
return lerp(inked, K.StoneColour(Noise, NoiseSampler, p - Stone.xyz, bent, d, paint, Rough, Stone.w, Seconds), k);""",
     Spot=node(stone, "TextureCoordinate", coordinate_index=0),
     **{name: (node(stone, "TextureSampleParameter2D", parameter_name=name, texture=noise, sampler_type=LINEAR), pin) for name, pin in (("Color", "RGB"), ("Bumps", "RGB"), ("Rough", "G"))})


def matte(owner, source, out, bends=True):
    if bends:
        edit.connect_material_property(shader(owner, "return Colour.rgb * Dim;", F3, Colour=(source, out), Dim=shaded(owner)), "", P.MP_BASE_COLOR)
    else:
        edit.connect_material_property(source, out, P.MP_BASE_COLOR)
    edit.connect_material_property(node(owner, "Constant", r=0.0), "", P.MP_SPECULAR)
    edit.connect_material_property(node(owner, "Constant", r=1.0), "", P.MP_ROUGHNESS)
    finish(owner)


# ---------- everything else: one flat colour that the ink pass turns to ink
flat = material("M_Flat", used_with_instanced_static_meshes=True)
folded(flat)
matte(flat, node(flat, "VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(0.05, 0.05, 0.05, 1)), "")

# ---------- rocks, fences and the lift: the tone is in the vertex colour
prop = material("M_Prop", used_with_instanced_static_meshes=True)
folded(prop)
matte(prop, node(prop, "VertexColor"), "")  # grey, but for the scarves of friends

# ---------- the models. Their paint is already in the values the ink pass reads, so it is not converted from sRGB.
MODELS = "/Game/Models"
ART = os.path.join(HERE, "..", "SourceArt")


def model(file, name, options, paint, slots):
    made = bring(os.path.join(ART, file), MODELS, name, options)
    worn = made.get_editor_property(slots)
    for index, slot in enumerate(worn):
        slot.set_editor_property("material_interface", paint)
        worn[index] = slot  # the loop hands out copies
    made.set_editor_property(slots, worn)
    unreal.EditorAssetLibrary.save_loaded_asset(made)
    if isinstance(made, unreal.SkeletalMesh):  # its skeleton is a file of its own
        unreal.EditorAssetLibrary.save_loaded_asset(made.get_editor_property("skeleton"))


def options(kind, data):
    made = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False,
                           import_as_skeletal=kind == unreal.FBXImportType.FBXIT_SKELETAL_MESH, automated_import_should_detect_type=False, mesh_type_to_import=kind).items():
        made.set_editor_property(key, value)
    detail = made.get_editor_property(data)
    detail.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    detail.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return made, detail


coat = picture(os.path.join(ART, "rider", "T_Rider_Ink.png"), MODELS, "T_Rider_Ink", unreal.TextureCompressionSettings.TC_DEFAULT)
person = material("M_Rider", used_with_skeletal_mesh=True)
# Sunlit is lower while the rider crosses a standing shadow. The red of the paint, which is only the scarf, takes
# the colour of Scarf in company, by Dyed. BoardSim/rig/main.js does the same.
worn = shader(person, """
float Red = saturate((Paint.r - max(Paint.g, Paint.b) * 1.35) * 5.0);
return lerp(Paint, Scarf * Paint.r / 0.53, Red * Dyed) * Sunlit;""", F3,
              Paint=(node(person, "TextureSample", texture=coat, sampler_type=LINEAR), "RGB"),
              Scarf=node(person, "VectorParameter", parameter_name="Scarf", default_value=unreal.LinearColor(0.53, 0.20, 0.10, 1)),
              Dyed=node(person, "ScalarParameter", parameter_name="Dyed", default_value=0.0),
              Sunlit=node(person, "ScalarParameter", parameter_name="Sunlit", default_value=1.0))
# Snow stuck to the clothes where the rider lay in it: BoardSim/core/Caked.h has the places and Look/caked.hlsl paints it.
patches = re.findall(r"^    \{\w+, \{([-\d., ]+)\}, ([\d.]+), \{", text(os.path.join("..", "BoardSim", "core", "Caked.h")), re.M)
if len(patches) != 32:
    raise RuntimeError(f"found {len(patches)} patches in Caked.h")  # SnowCover.cpp sends three to a parameter
resting = node(person, "VertexInterpolator")
edit.connect_material_expressions(node(person, "PreSkinnedPosition"), "", resting, "")
amounts = {f"On{k}": node(person, "VectorParameter", parameter_name=f"Caked_{k}", default_value=unreal.LinearColor(0, 0, 0, 0)) for k in range((len(patches) + 2) // 3)}
# The board is painted by Look/decks.hlsl, by which one it is.
snowed = shader(person, "struct FCaked {\n" + text("caked.hlsl") + text("decks.hlsl") + "\n}; FCaked K;\n"
                f"const float4 Where[{len(patches)}] = {{ {', '.join(f'float4({at}, {reach})' for at, reach in patches)} }};\n"
                f"const float3 On[{len(amounts)}] = {{ {', '.join(amounts)} }};\n" + """
float Thick = 0.0;
for (int i = 0; i < %d; i++) { Thick = max(Thick, K.CakedAt(Rest / 100.0, Where[i], On[i / 3][i %% 3])); }
float3 Dressed = K.DeckPaint(Rest / 100.0, Deck, Worn / max(Sunlit, 0.001)) * Sunlit;
return lerp(Dressed, Sunlit * float3(0.95, 0.95, 0.95), K.CakedShows(Rest / 100.0, Thick));""" % len(patches), F3,
                Rest=resting, Worn=worn, Deck=node(person, "ScalarParameter", parameter_name="Deck", default_value=0.0), Sunlit=node(person, "ScalarParameter", parameter_name="Sunlit", default_value=1.0), **amounts)
matte(person, snowed, "", bends=False)  # the land lies still where the rider is
model("rider/SK_Rider.fbx", "SK_Rider", options(unreal.FBXImportType.FBXIT_SKELETAL_MESH, "skeletal_mesh_import_data")[0], person, "materials")

# The other riders: light models on the rider's own skeleton, one material each. `Paint` picks between the
# two outfits painted for it, T_Other_<name>_A and _B.
for file in sorted(glob.glob(os.path.join(ART, "others", "SK_Other_*.fbx"))):
    name = os.path.basename(file)[9:-4]
    first, second = (picture(os.path.join(ART, "others", f"T_Other_{name}_{k}.png"), MODELS, f"T_Other_{name}_{k}", unreal.TextureCompressionSettings.TC_DEFAULT) for k in "AB")
    dressed = material(f"M_Other_{name}", used_with_skeletal_mesh=True)
    folded(dressed)
    matte(dressed, node(dressed, "TextureSampleParameter2D", parameter_name="Paint", texture=first, sampler_type=LINEAR), "RGB")
    same = options(unreal.FBXImportType.FBXIT_SKELETAL_MESH, "skeletal_mesh_import_data")[0]
    same.set_editor_property("skeleton", unreal.load_asset(MODELS + "/SK_Rider").get_editor_property("skeleton"))
    model(f"others/SK_Other_{name}.fbx", f"SK_Other_{name}", same, dressed, "materials")

# Tree vertices carry ink: red is how dense it is, blue how much bare paper shows.
# Models that draw in to their next simpler shape before Unreal swaps the two (Look/grow.hlsl) carry the way there in UV
# channels 1 to 4. Older ones do not, and would be torn apart.
KINDS = ("SM_Fir_Tall", "SM_Fir_Slim", "SM_Fir_Wide", "SM_Fir_Young", "SM_Pine_Twisted")


def grows(name):
    with open(os.path.join(ART, "trees", f"{name}.fbx"), "rb") as f:
        return b"Grow3" in f.read()


grown = all(grows(name) for name in KINDS)
if not grown:
    unreal.log_warning("SourceArt/trees holds older trees: they will jump from one shape to the next. Fetch the newest SourceArt.zip.")
def minus(owner, a, b):
    made = node(owner, "Subtract")
    edit.connect_material_expressions(a, "", made, "A")
    edit.connect_material_expressions(b, "", made, "B")
    return made


def swayed(owner, pulled, reach, foot):
    """Pulled, and what a gust adds to it at a point that lies Reach from the foot of its tree."""
    return shader(owner, "float High = Reach.z / 100.0;\nfloat2 Lean = float2(0.0, 0.0);\n" + "".join(f"if (distance(Foot.xy, S{k}.xy) < 30.0) {{ Lean = S{k}.zw; }}\n" for k in range(8)) + "return Pulled + float3(Lean * High * High * 100.0, 0.0);", F3,
                  Pulled=pulled, Reach=reach, Foot=foot, **{f"S{k}": node(owner, "CollectionParameter", collection=shared, parameter_name=f"Shaken{k}") for k in range(8)})


SNAP = "struct FSnap\n{\n" + text("snap.hlsl") + "\n};\nFSnap Trunk;\n"


def thinned(owner, foot):
    """How thin the tree at Foot is drawn, 0 for most. For the corners, as only they know which tree they belong to."""
    return shader(owner, "".join(f"if (T{k}.w > 0.0 && distance(Foot.xy, T{k}.xy) < 30.0) {{ return T{k}.w; }}\n" for k in range(len(THINNED))) + "return 0.0;", F1,
                  Foot=foot, **{f"T{k}": node(owner, "CollectionParameter", collection=shared, parameter_name=name) for k, name in enumerate(THINNED)})


def bent(owner, foot):
    """How far over the tree at Foot is, in x, and from how many metres up it folds, in y. 0 for one that stands."""
    return shader(owner, "float2 Fold = float2(0.0, 0.0);\n" + "".join(f"if (B{k}.w > 0.0 && distance(Foot.xy, B{k}.xy) < 30.0) {{ Fold = B{k}.zw; }}\n" for k in range(8)) + "return Fold;", F2,
                  Foot=foot, **{f"B{k}": node(owner, "CollectionParameter", collection=shared, parameter_name=f"Bent{k}") for k in range(8)})


GROW = "struct FGrow\n{\n" + text("grow.hlsl") + "\n};\nFGrow K;\n"


def tree(name, thin):
    """The material of the trees. With thin, of those between the camera and the rider: AScenery puts it in their place."""
    wood = material(name, used_with_instanced_static_meshes=True, tangent_space_normal=not grown, blend_mode=unreal.BlendMode.BLEND_MASKED if thin else unreal.BlendMode.BLEND_OPAQUE)

    def placed(source):
        """A point on the model, in cm, where it stands in the world."""
        made = node(wood, "TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
        edit.connect_material_expressions(source, "", made, "")
        return made

    foot = placed(node(wood, "Constant3Vector", constant=unreal.LinearColor(0, 0, 0, 0)))
    share = thinned(wood, foot)
    where = node(wood, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    reach = minus(wood, where, foot)
    pulled = node(wood, "Constant3Vector", constant=unreal.LinearColor(0, 0, 0, 0))
    colour, facing, eye = node(wood, "VertexColor"), node(wood, "VertexNormalWS"), node(wood, "CameraPositionWS")
    tone = shader(wood, "return float2(Ink, Bare);", F2, Ink=(colour, "R"), Bare=(colour, "B"))
    over = bent(wood, foot)
    upward = minus(wood, placed(node(wood, "Constant3Vector", constant=unreal.LinearColor(0, 0, 100, 0))), foot)  # as long as the tree is large
    if grown:
        to, size, turned, painted = (node(wood, "TextureCoordinate", coordinate_index=k) for k in (1, 2, 3, 4))
        drawing = shader(wood, GROW + """
    float3 Middle = From + Up * abs(Size.y) * 0.85;
    return K.DrawnIn(Size.y * length(Up) / 100.0, length(Middle) / 100.0, max(abs(ResolvedView.ViewToClip[0][0]), abs(ResolvedView.ViewToClip[1][1])));""", F1,
                         Size=size, Up=upward, From=minus(wood, foot, eye))
        way = minus(wood, placed(shader(wood, "return float3(To, Size.x) * 100.0;", F3, To=to, Size=size)), foot)
        there = minus(wood, placed(shader(wood, GROW + "return K.Unfolded(Turned) * 100.0;", F3, Turned=turned)), foot)
        pulled = shader(wood, "return Way * In;", F3, Way=way, In=drawing)
        smooth_facing, smooth_tone = node(wood, "VertexInterpolator"), node(wood, "VertexInterpolator")
        edit.connect_material_expressions(shader(wood, SNAP + "return Trunk.SnapTurned(normalize(lerp(Out, normalize(There), In)), Trunk.SnapTurn(Reach / 100.0, Fold.x, max(Fold.y, 0.01)));", F3,
                                                 Out=facing, There=there, In=drawing, Reach=reach, Fold=over), "", smooth_facing, "")
        edit.connect_material_expressions(shader(wood, "return lerp(Tone, Painted, In);", F2, Tone=tone, Painted=painted, In=drawing), "", smooth_tone, "")
        edit.connect_material_property(shader(wood, "return normalize(Out);", F3, Out=smooth_facing), "", P.MP_NORMAL)
        tone = smooth_tone
    pulled = shader(wood, SNAP + """
if (Fold.y <= 0.0) { return Pulled; }
return Trunk.SnapPlaced((Reach + Pulled) / 100.0, Reach / 100.0, Fold.x, Fold.y) * 100.0 - Reach;""", F3, Pulled=swayed(wood, pulled, reach, foot), Reach=reach, Fold=over)
    if thin:
        limb = node(wood, "VertexInterpolator")
        edit.connect_material_expressions(shader(wood, "return Reach / length(Up);", F3, Reach=reach, Up=upward), "", limb, "")
        drawn = node(wood, "VertexInterpolator")
        edit.connect_material_expressions(share, "", drawn, "")
        share = drawn
        edit.connect_material_property(shader(wood, GROW + "return K.Held(Limb) < Share * 0.84 ? 0.0 : 1.0;", F1, Limb=limb, Share=share), "", P.MP_OPACITY_MASK)
    else:  # a tree that is drawn thin elsewhere shrinks to nothing, but keeps its shadow
        pulled = shader(wood, """
    #if SHADOW_DEPTH_SHADER
    return Pulled;
    #else
    return Share > 0.0 ? -Reach : Pulled;
    #endif""", F3, Pulled=pulled, Reach=reach, Share=share)
    folded(wood, pulled)
    # Frost that cloud and wind have built up on the side the wind comes from, as in treeMaterial of BoardSim/rig/main.js.
    rime = node(wood, "ComponentMask", r=True, g=False, b=False, a=False)
    edit.connect_material_expressions(node(wood, "CollectionParameter", collection=shared, parameter_name="Rimed"), "", rime, "")
    frost = node(wood, "VertexInterpolator")
    edit.connect_material_expressions(shader(wood, """
    float Own = frac(sin(dot(floor(Foot.xy / 25.0), float2(12.9898, 78.233))) * 43758.5453);
    float High = 1.0 - smoothstep(28000.0, 76000.0, Foot.x - 100000.0 * smoothstep(100000.0, 150000.0, -Foot.y) + 26000.0 * (Own - 0.5));
    float Laden = saturate(On - 1.0);  // snow that fell lies on top of every branch
    High = lerp(High, 1.0, Laden);
    return min(On, 1.0) * High * smoothstep(-0.05, 0.35, lerp(dot(Out, float3(-0.55, -0.835, 0.35)), 0.9 * Out.z + 0.25 * Own, Laden));""", F1, On=rime, Foot=foot, Out=facing), "", frost, "")
    # Far off a white tree would vanish against the snow, so there the frost is greyer.
    matte(wood, shader(wood, "return lerp(lerp(0.04 + 0.5 * (1.0 - Tone.x) + 0.25 * Tone.y, lerp(1.0, 0.5, smoothstep(6000.0, 16000.0, distance(Where, Eye))), Frost), 0.5, 0.75 * Thin);", F3,
                       Tone=tone, Frost=frost, Where=where, Eye=eye, Thin=share if thin else node(wood, "Constant", r=0.0)), "")
    return wood


wood = tree("M_Tree", False)
tree("M_TreeThin", True)
planted, detail = options(unreal.FBXImportType.FBXIT_STATIC_MESH, "static_mesh_import_data")
detail.set_editor_property("import_mesh_lods", True)
detail.set_editor_property("generate_lightmap_u_vs", False)  # nothing is baked, and they would take a channel
# The share of the screen a tree fills when it drops to each simpler shape: Look/grow.hlsl goes by these. Left to itself, Unreal drops far too early.
planted.set_editor_property("auto_compute_lod_distances", False)
for level, share in enumerate((1.0, 0.3 if grown else 0.4, 0.12)):
    planted.set_editor_property(f"lod_distance{level}", share)
detail.set_editor_property("combine_meshes", False)
for name in KINDS:
    model(f"trees/{name}.fbx", name, planted, wood, "static_materials")

# ---------- Christmas lights: a small square a bulb, which turns to the eye. The first UV is the corner, the second the bulb's number.
bulbs = material("M_Bulbs", blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, used_with_instanced_static_meshes=True)
BULBS = "struct FBulbs\n{\n" + text("bulbs.hlsl") + "\n};\nFBulbs K;\n"
corner, number, eye = node(bulbs, "TextureCoordinate", coordinate_index=0), node(bulbs, "TextureCoordinate", coordinate_index=1), node(bulbs, "CameraPositionWS")
where = node(bulbs, "WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
foot = node(bulbs, "TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
edit.connect_material_expressions(node(bulbs, "Constant3Vector", constant=unreal.LinearColor(0, 0, 0, 0)), "", foot, "")
dusk = shader(bulbs, BULBS + "return K.BulbDusk(Wash, Night);", F1, Wash=node(bulbs, "ScalarParameter", parameter_name="Wash", default_value=0.25), Night=node(bulbs, "ScalarParameter", parameter_name="Night", default_value=0.0))
moved = shader(bulbs, BULBS + """
float3 from = Where - Eye;
float away = max(length(from), 1.0);
float3 across = normalize(ResolvedView.ViewRight), upward = normalize(ResolvedView.ViewUp);
return (across * Corner.x + upward * Corner.y) * K.BulbReach(away / 100.0, Dusk) * 100.0 - from * min(15.0, 0.5 * away) / away; // in front of the twig it hangs on
""", F3, Where=where, Eye=eye, Corner=corner, Dusk=dusk)
folded(bulbs, swayed(bulbs, moved, minus(bulbs, where, foot), foot))
paint = node(bulbs, "VertexInterpolator")  # worked out at the corners, as only they know which tree they belong to
edit.connect_material_expressions(shader(bulbs, BULBS + """
return K.BulbColour(Number.x, Foot.xy / 100.0) * K.BulbGlow(Number.x, Foot.xy / 100.0, Seconds) * (1.0 - 0.8 * Hides); // on a tree that is drawn thin""", F3,
                                        Foot=foot, Number=number, Seconds=node(bulbs, "Time"), Hides=thinned(bulbs, foot)), "", paint, "")
laid = dict(Paint=paint, Corner=corner, Dusk=dusk)
edit.connect_material_property(shader(bulbs, BULBS + "return K.BulbPaint(Paint, length(Corner), Dusk).rgb;", F3, **laid), "", P.MP_EMISSIVE_COLOR)
edit.connect_material_property(shader(bulbs, BULBS + "return K.BulbPaint(Paint, length(Corner), Dusk).a;", F1, **laid), "", P.MP_OPACITY)
finish(bulbs)
unreal.log("Ink look built")
