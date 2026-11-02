"""Run once in UE 5.6 Python console after building Catch_ItEditor. Existing widget must be empty."""
import unreal as u,os,json
project=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
if level.is_in_play_in_editor():raise RuntimeError('Stop Play first')
if u.EditorLoadingAndSavingUtils.get_dirty_map_packages() or u.EditorLoadingAndSavingUtils.get_dirty_content_packages():raise RuntimeError('Save existing changes before menu authoring')
def import_asset(relative,directory,name):
    task=u.AssetImportTask()
    task.filename=os.path.join(project,relative)
    task.destination_path=directory;task.destination_name=name
    task.automated=True;task.save=True;task.replace_existing=False
    if not assets.does_asset_exist(directory+'/'+name):u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    result=u.load_asset(directory+'/'+name)
    if result is None:raise RuntimeError('Import failed: '+name)
    return result
texture=import_asset('Content/Chanho/UI/Art/Source/T_MainMenuMuseum.png','/Game/Chanho/UI/Art','T_MainMenuMuseum')
texture.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
texture.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
texture.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
assets.save_loaded_asset(texture)
import_asset('Content/Chanho/UI/Audio/Source/S_UI_Preview.wav','/Game/Chanho/UI/Audio','S_UI_Preview')
backup='/Game/Chanho/UI/Backups/WBP_MainMenu_BeforeDesign_20261102'
if not assets.does_asset_exist(backup):
    if not assets.duplicate_asset('/Game/Chanho/UI/WBP_MainMenu',backup):raise RuntimeError('Widget backup failed')
if not u.CatchMenuDesignLibrary.build_main_menu_design():raise RuntimeError('Menu design creation/compilation failed')
exec(compile(open(os.path.join(project,'Scripts/UI/polish_main_menu.py'),encoding='utf8').read(),'polish_main_menu.py','exec'))
if not assets.save_asset('/Game/Chanho/UI/WBP_MainMenu'):raise RuntimeError('Widget save failed')
map_path='/Game/Chanho/Maps/L_MainMenu'
if assets.does_asset_exist(map_path):raise RuntimeError('Menu level already exists; open it manually instead of replacing it')
if not level.new_level(map_path,False):raise RuntimeError('Menu level creation failed')
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode',u.load_class(None,'/Script/Catch_It.CatchMenuGameMode'))
if not level.save_current_level():raise RuntimeError('Menu level save failed')
u.get_editor_subsystem(u.AssetEditorSubsystem).open_editor_for_assets([u.load_asset('/Game/Chanho/UI/WBP_MainMenu')])
report=dict(widget='/Game/Chanho/UI/WBP_MainMenu',menu_map=map_path,backup=backup,native_parent='/Script/Catch_It.CatchMainMenuWidget',network='Create/find delegates ready, online backend not implemented',audio='Saved master volume and mute; original preview chime')
os.makedirs(os.path.join(project,'Docs/UI'),exist_ok=True)
json.dump(report,open(os.path.join(project,'Docs/UI/main_menu_build.json'),'w',encoding='utf8'),indent=2)
u.log('CATCH MAIN MENU APPLY PASS '+json.dumps(report))
