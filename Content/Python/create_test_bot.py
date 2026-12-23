import unreal

BP_FOLDER = '/Game/MyStuff/Blueprints'
BP_NAME = 'BP_TestBot'
BP_PATH = f'{BP_FOLDER}/{BP_NAME}'
MESH_PATH = '/Game/MyStuff/assets/character-employee'
WALK_ANIM_PATH = '/Game/MyStuff/assets/character-employeewalk'

if not unreal.EditorAssetLibrary.does_directory_exist(BP_FOLDER):
    unreal.EditorAssetLibrary.make_directory(BP_FOLDER)

bp = unreal.load_asset(BP_PATH)
if not bp:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.AisleRushTestBot)
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    bp = asset_tools.create_asset(BP_NAME, BP_FOLDER, unreal.Blueprint, factory)
    print('Created Blueprint:', BP_PATH)
else:
    print('Loaded existing Blueprint:', BP_PATH)

gen_class = bp.generated_class()
cdo = unreal.get_default_object(gen_class)

cdo.set_editor_property('patrol_distance', 120.0)
cdo.set_editor_property('bot_walk_speed', 160.0)

mesh_asset = unreal.load_asset(MESH_PATH)
walk_anim = unreal.load_asset(WALK_ANIM_PATH)

mesh_comp = cdo.get_editor_property('mesh')
if mesh_comp and mesh_asset:
    mesh_comp.set_skeletal_mesh(mesh_asset)
    bounds = mesh_asset.get_bounds()
    raw_height = max(bounds.box_extent.z * 2.0, 1.0)
    scale_factor = 1.0
    if raw_height < 120.0:
        scale_factor = min(max(165.0 / raw_height, 1.0), 3.0)
    mesh_comp.set_relative_scale3d(unreal.Vector(scale_factor, scale_factor, scale_factor))
    mesh_comp.set_relative_location(unreal.Vector(0.0, 0.0, -96.0), False, False)
    mesh_comp.set_relative_rotation(unreal.Rotator(0.0, 0.0, 0.0), False, False)
    mesh_comp.set_editor_property('owner_no_see', False)
    if walk_anim:
        mesh_comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        mesh_comp.set_editor_property('animation_data', unreal.SingleAnimationPlayData(anim_to_play=walk_anim, saved_looping=True, saved_playing=True))
    print(f'Assigned mesh: {MESH_PATH}, raw_height={raw_height:.1f}, scale={scale_factor:.2f}')

cap_comp = cdo.get_editor_property('capsule_component')
if cap_comp and mesh_asset:
    cap_comp.set_hidden_in_game(True)

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
print('Compiled and saved:', BP_PATH)

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
existing_bots = [a for a in eas.get_all_level_actors() if a.get_class() == gen_class]
for old_bot in existing_bots:
    eas.destroy_actor(old_bot)

spawn_loc = unreal.Vector(0.0, 0.0, 120.0)
spawn_rot = unreal.Rotator(0.0, 0.0, 0.0)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PlayerStart):
        spawn_loc = a.get_actor_location() + a.get_actor_forward_vector() * 200.0
        spawn_rot = a.get_actor_rotation()
        break

bot = eas.spawn_actor_from_class(gen_class, spawn_loc, spawn_rot)
if bot:
    bot.set_actor_label('BP_TestBot_1')
    bot.set_editor_property('patrol_distance', 120.0)
    bot.set_editor_property('bot_walk_speed', 160.0)
    print('Spawned BP_TestBot_1 at:', spawn_loc)

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
print('Saved current level!')
