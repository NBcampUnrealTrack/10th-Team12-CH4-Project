"""Run using UE 5.6 PythonScript commandlet after compiling Catch_ItEditor."""
import unreal as u
import os, json
assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
project=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
widget='/Game/YunHongIn/UI/WBP_Lobby'
art='/Game/YunHongIn/UI/Art/T_LobbyRoles'
map_path='/Game/YunHongIn/Maps/L_Lobby'
if not assets.does_asset_exist(art):
    task=u.AssetImportTask()
    task.filename=os.path.join(project,'Content/YunHongIn/UI/Art/Source/T_LobbyRoles.png')
    task.destination_path='/Game/YunHongIn/UI/Art'
    task.destination_name='T_LobbyRoles'
    task.automated=True;task.save=True;task.replace_existing=False
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture=u.load_asset(art)
assert texture, 'Role artwork import failed'
texture.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
texture.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
texture.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
assets.save_loaded_asset(texture)
if not assets.does_asset_exist(widget):
    factory=u.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class',u.CatchLobbyWidget)
    bp=u.AssetToolsHelpers.get_asset_tools().create_asset('WBP_Lobby','/Game/YunHongIn/UI',u.WidgetBlueprint,factory)
    assert bp, 'Widget creation failed'
    assert u.CatchLobbyDesignLibrary.build_lobby_design(), 'UMG compile failed'
    assert assets.save_loaded_asset(bp), 'Widget save failed'
assert level.load_level(map_path), 'Lobby map not found'
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode',u.CILobbyGameMode)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
if not any(isinstance(actor,u.PlayerStart) for actor in actors.get_all_level_actors()):
    actors.spawn_actor_from_class(u.PlayerStart,u.Vector(0,0,100))
assert level.save_current_level(), 'Lobby map save failed'
u.log('CATCH LOBBY SETUP PASS: '+map_path+' -> CILobbyGameMode, '+widget)
