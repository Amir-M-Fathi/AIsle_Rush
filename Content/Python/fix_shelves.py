import unreal

mesh = unreal.load_asset('/Game/MyStuff/assets/shelf-bags')
if mesh:
    bs = mesh.get_editor_property('body_setup')
    if bs:
        old_flag = bs.get_editor_property('collision_trace_flag')
        agg = bs.get_editor_property('agg_geom')
        print(f'shelf-bags old trace flag: {old_flag}, convex: {len(agg.get_editor_property("convex_elems"))}, boxes: {len(agg.get_editor_property("box_elems"))}')
        bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        saved = unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
        print(f'shelf-bags set to CTF_USE_COMPLEX_AS_SIMPLE, saved: {saved}')

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.ShelfSpawner):
        a.set_editor_property('row_height_fractions', [0.28, 0.58, 0.88])
        a.set_editor_property('side_depth_fractions', [-0.42, 0.42])
        a.set_editor_property('vertical_padding', 10.0)
        a.set_editor_property('slots_per_row', 3)
        print('Updated ShelfSpawner layout:', a.get_actor_label())
    elif 'shelf-bags' in a.get_actor_label().lower() or 'shelf-bags' in a.get_name().lower():
        sm = a.get_editor_property('static_mesh_component')
        if sm:
            sm.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
            sm.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_BLOCK)
            print('Verified collision on shelf actor:', a.get_actor_label())

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
print('Done and saved level!')
