# Imports the .wav files beside this one into Content/Sound. Run it again after changing any of them:
#   UnrealEditor-Cmd.exe SnowboardCarve.uproject -run=pythonscript -script="<full path>/Sound/import_sounds.py"
import glob
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
# The newer importer writes the full path on this PC into every asset, and the repository is public.
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.WAV 0")
for file in sorted(glob.glob(os.path.join(HERE, "*.wav"))):
    name = os.path.splitext(os.path.basename(file))[0].capitalize()
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path="/Game/Sound", destination_name=name, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(f"/Game/Sound/{name}")
    if not made:
        raise RuntimeError(f"could not import {file}")
    unreal.EditorAssetLibrary.save_loaded_asset(made)
unreal.log("Sounds imported")
