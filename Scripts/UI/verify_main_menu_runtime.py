"""Run from editor Python console while L_MainMenu is playing; restores normal initial UI/audio."""
import unreal as u,os,json
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
if world is None:raise RuntimeError('Play L_MainMenu first')
menus=u.WidgetLibrary.get_all_widgets_of_class(world,u.CatchMainMenuWidget,False)
assert len(menus)==1,str(menus)
menu=menus[0]
objects=[obj for obj in u.ObjectIterator(u.Widget) if obj.get_path_name().startswith(menu.get_path_name()+'.')]
widgets={x.get_name():x for x in objects if isinstance(x,u.Widget)}
assert len(widgets)>60,len(widgets)
routes={'Play':1,'Rules':2,'Options':3,'Credits':4,'QuitPrompt':5,'Host':6,'Find':7}
for method,index in routes.items():
    menu.call_method(method)
    assert menu.get_menu_page()==index,method
menu.call_method('Back');assert menu.get_menu_page()==1
menu.call_method('Back');assert menu.get_menu_page()==0
entry=widgets['Input_RoomName']
for bad in ('   ','x'*25):
    entry.set_text(bad);menu.call_method('Create');assert '1~24' in str(widgets['Status_Host'].get_text())
entry.set_text('야간 박물관');menu.call_method('Create')
assert '네트워크' in str(widgets['Status_Host'].get_text())
menu.call_method('RefreshRooms');assert '네트워크' in str(widgets['Status_Find'].get_text())
menu.call_method('VolumeChanged',(.35,));assert '35' in str(widgets['Text_Volume'].get_text())
menu.call_method('MuteChanged',(True,))
project=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
settings=os.path.join(project,'Saved/Config/WindowsEditor/GameUserSettings.ini')
text=open(settings,encoding='utf8').read();assert 'Muted=True' in text
menu.call_method('VolumeChanged',(.8,));menu.call_method('MuteChanged',(False,))
widgets['Slider_Master'].set_value(.8);widgets['Check_Mute'].set_is_checked(False)
entry.set_text('');menu.set_session_status(u.Text(''));menu.show_menu_page(0)
report=dict(status='PASS',runtime_widget=menu.get_path_name(),designer_widgets=len(widgets),routes=routes,back_navigation=True,room_name_validation=True,network_placeholder_honest=True,volume_and_mute_persisted=True,restored_master_volume=.8,restored_muted=False)
json.dump(report,open(os.path.join(project,'Docs/UI/main_menu_runtime_validation.json'),'w',encoding='utf8'),indent=2)
u.log('CATCH MENU RUNTIME VALIDATION PASS '+json.dumps(report))
u.SystemLibrary.execute_console_command(world,'Shot SHOWUI filename=C:/Users/akime/Documents/Codex/2026-10-30/d/outputs/CatchIt_MainMenu_UE.png -nosuffix')
