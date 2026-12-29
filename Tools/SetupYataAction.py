"""Run once in Unreal Editor outside Play. Existing assets are never replaced."""
import unreal as u
from pathlib import Path
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Tools'/'YataAction'
dst='/Game/MyStuff/Audio/YataAction'
lib=u.EditorAssetLibrary
if not lib.does_directory_exist(dst):
    lib.make_directory(dst)
for name in ["S_Yata_"+x for x in ("Charge","Throw","Impact","Stun")]:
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
    u.log('Yata action ready: '+path)

# Validate both source files before touching either. Preserve encoding and line endings.
import re
from datetime import datetime
root=src.parent.parent
module=root/'Source'/'Aisle_Rush'
if not (module/'YataActionAudio.h').exists():
    raise RuntimeError('Extract the Source folder beside Tools first.')
plans={
    'Aisle_RushCharacter':[
      (rb'bIsChargingThrow\s*=\s*true\s*;', 'Charge(this,MaxChargeTime)'),
      (rb'bIsChargingThrow\s*=\s*false\s*;', 'StopCharge(this)'),
      (rb'bIsStunned\s*=\s*true\s*;', 'Stun(this)')],
    'GrabComponent':[
      (rb'HeldComponent->AddImpulse\([^;]*ImpulseStrength[^;]*\);','Launch(GetOwner(),HeldComponent,ChargeRatio)')]
}
updates={}
for stem,rules in plans.items():
    f=module/(stem+'.cpp')
    old=f.read_bytes()
    nl=b'\r\n' if b'\r\n' in old else b'\n'
    inc=b'#include "YataActionAudio.h"'
    calls=[('UYataActionAudio::'+call+';').encode() for _,call in rules]
    if inc in old and all(old.count(c)==1 for c in calls):
        continue
    if b'YataActionAudio' in old:
        raise RuntimeError('Partial integration. Check '+str(f))
    anchor=('#include "'+stem+'.h"').encode()
    if old.count(anchor)!=1:
        raise RuntimeError('Unexpected include in '+str(f))
    new=old.replace(anchor,anchor+nl+inc)
    for (pattern,_),call in zip(rules,calls):
        matches=list(re.finditer(rb'^([ \t]*)'+pattern+rb'(?=[ \t]*(?://[^\r\n]*)?\r?$)',new,re.M))
        if len(matches)!=1:
            raise RuntimeError('Source version mismatch. No source edits. Check '+str(f)+' '+call.decode())
        m=matches[0]
        pos=new.index(b'\n',m.end())+1
        new=new[:pos]+m.group(1)+call+nl+new[pos:]
    updates[f]=(old,new)
if updates:
    backup=root/'Saved'/'YataActionBackup'/datetime.now().strftime('%Y%m%d_%H%M%S_%f')
    backup.mkdir(parents=True)
    for f,(old,new) in updates.items():
        (backup/f.name).write_bytes(old)
    changed=[]
    try:
        for f,(old,new) in updates.items():
            if f.read_bytes()!=old:
                raise RuntimeError('Source changed during install')
            temp=f.with_suffix('.cpp.yatatmp')
            temp.write_bytes(new)
            temp.replace(f)
            changed.append(f)
    except Exception:
        for f in changed:
            f.write_bytes(updates[f][0])
        raise
    u.log('Source backups: '+str(backup))
u.log('YataAction ready. Close Unreal and build Aisle_RushEditor.')
