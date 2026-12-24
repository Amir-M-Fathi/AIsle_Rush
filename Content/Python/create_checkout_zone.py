import unreal

BP_FOLDER = '/Game/MyStuff/Blueprints'
BP_NAME = 'BP_CheckoutZone'
BP_PATH = f'{BP_FOLDER}/{BP_NAME}'

if not unreal.EditorAssetLibrary.does_directory_exist(BP_FOLDER):
    unreal.EditorAssetLibrary.make_directory(BP_FOLDER)

bp = unreal.load_asset(BP_PATH)
if not bp:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.AisleCheckoutZone)
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    bp = asset_tools.create_asset(BP_NAME, BP_FOLDER, unreal.Blueprint, factory)
    print('Created Blueprint:', BP_PATH)
else:
    print('Loaded existing Blueprint:', BP_PATH)

gen_class = bp.generated_class()
cdo = unreal.get_default_object(gen_class)
cdo.set_editor_property('zone_radius', 260.0)
cdo.set_editor_property('zone_color', unreal.LinearColor(0.08, 0.45, 1.0, 1.0))

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
print('Compiled and saved:', BP_PATH)

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing = [a for a in eas.get_all_level_actors() if a.get_class() == gen_class]
if existing:
    print('BP_CheckoutZone already exists in level:', existing[0].get_actor_label())
else:
    zone = eas.spawn_actor_from_class(gen_class, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
    if zone:
        zone.set_actor_label('BP_CheckoutZone_Center')
        print('Spawned BP_CheckoutZone_Center at origin (0,0,0)')

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
print('Saved current level!')
