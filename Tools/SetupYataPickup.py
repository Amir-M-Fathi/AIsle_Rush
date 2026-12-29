"""Run once in Unreal Editor outside Play. Existing assets are never replaced."""
import unreal as u
from pathlib import Path
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Tools'/'YataPickupV2'
dst='/Game/MyStuff/Audio/YataPickupV2'
lib=u.EditorAssetLibrary
if not lib.does_directory_exist(dst):
    lib.make_directory(dst)
for name in ["S_YataPickup_"+x for x in ("Cart","Item")]:
    path=dst+'/'+name
    if not lib.does_asset_exist(path):
        wav=src/(name+'.wav')
        if not wav.is_file():
            raise FileNotFoundError(str(wav))
        job=u.AssetImportTask()
        for prop,value in dict(filename=str(wav),destination_path=dst,destination_name=name,automated=True,replace_existing=False,save=False).items():
            job.set_editor_property(prop,value)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([job])
        asset=lib.load_asset(path)
        if not isinstance(asset,u.SoundWave):
            raise RuntimeError('Import failed: '+path)
        asset.set_editor_property('looping',False)
        if not lib.save_loaded_asset(asset,False):
            raise RuntimeError('Save failed: '+path)
    else:
        asset=lib.load_asset(path)
        if not isinstance(asset,u.SoundWave) or asset.get_editor_property('looping'):
            raise RuntimeError('Existing asset left unchanged. Check Sound Wave and disable Looping manually: '+path)
    u.log('Yata pickup ready: '+path)

u.log('YataPickupV2: both assets ready. Stop Play and start again.')
