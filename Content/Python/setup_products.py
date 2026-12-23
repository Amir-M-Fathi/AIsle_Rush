import json
import unreal

DT_FOLDER = '/Game/MyStuff/Data'
DT_NAME = 'DT_Products'
DT_PATH = f'{DT_FOLDER}/{DT_NAME}'

PRODUCTS = [
    ('bag_01', 'Paper Bag', 'Bag', '/Game/MyStuff/assets/bag', 1.5, 12.0, 10, 15.0),
    ('bag_02', 'Snack Bag', 'Bag', '/Game/MyStuff/assets/bag_1', 1.5, 15.0, 12, 15.0),
    ('bottle_01', 'Bottle', 'Bottle', '/Game/MyStuff/assets/bottle', 1.8, 18.0, 15, 15.0),
    ('bottle_02', 'Juice Bottle', 'Bottle', '/Game/MyStuff/assets/bottle_1', 1.8, 20.0, 18, 15.0),
    ('box_01', 'Cereal Box', 'Box', '/Game/MyStuff/assets/box', 1.6, 22.0, 20, 15.0),
    ('box_02', 'Pasta Box', 'Box', '/Game/MyStuff/assets/box_1', 1.6, 16.0, 15, 15.0),
    ('bread_01', 'Bread Loaf', 'Bread', '/Game/MyStuff/assets/bread', 1.7, 14.0, 12, 12.0),
    ('bread_02', 'Artisan Bread', 'Bread', '/Game/MyStuff/assets/bread_1', 1.7, 19.0, 16, 12.0),
    ('can_01', 'Soda Can', 'Can', '/Game/MyStuff/assets/can', 1.8, 8.0, 8, 10.0),
    ('can_02', 'Soup Can', 'Can', '/Game/MyStuff/assets/can_1', 1.8, 11.0, 10, 12.0),
    ('carton_01', 'Milk Carton', 'Carton', '/Game/MyStuff/assets/carton', 1.7, 15.0, 14, 15.0),
    ('carton_02', 'Juice Carton', 'Carton', '/Game/MyStuff/assets/carton_1', 1.7, 17.0, 15, 15.0),
]

if not unreal.EditorAssetLibrary.does_directory_exist(DT_FOLDER):
    unreal.EditorAssetLibrary.make_directory(DT_FOLDER)

dt = unreal.load_asset(DT_PATH)
if not dt:
    factory = unreal.DataTableFactory()
    factory.struct = unreal.ProductData.static_struct()
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    dt = asset_tools.create_asset(DT_NAME, DT_FOLDER, unreal.DataTable, factory)

rows = []
for pid, dname, ptype, mesh_path, scale, price, score, mass in PRODUCTS:
    mesh_obj = unreal.load_asset(mesh_path)
    if not mesh_obj:
        print(f'Skipping missing mesh: {mesh_path}')
        continue
    rows.append({
        'Name': pid,
        'ProductId': pid,
        'DisplayName': dname,
        'ProductType': ptype,
        'Mesh': mesh_obj.get_path_name(),
        'MeshScale': {'X': scale, 'Y': scale, 'Z': scale},
        'Price': price,
        'Score': score,
        'MassInKg': mass,
    })

json_str = json.dumps(rows)
ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, json_str)
print('Filled DT_Products:', ok, 'rows:', len(rows))
saved_dt = unreal.EditorAssetLibrary.save_loaded_asset(dt, only_if_is_dirty=False)
print('Saved DT_Products:', saved_dt)

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
spawner = None
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.ShelfSpawner):
        spawner = a
        break

if not spawner:
    spawner = eas.spawn_actor_from_class(unreal.ShelfSpawner, unreal.Vector(2860.0, -95.0, 20.0), unreal.Rotator(0.0, 0.0, 0.0))
    if spawner:
        spawner.set_actor_label('ShelfSpawner_Main')
        print('Spawned ShelfSpawner_Main')

if spawner:
    spawner.set_editor_property('product_data_table', dt)
    spawner.set_editor_property('shelf_name_filter', 'shelf-bags')
    print('Assigned DT_Products to', spawner.get_actor_label())
    unreal.EditorLevelLibrary.save_current_level()
    print('Saved current level!')
