import unreal as u,os,json
root='/Game/Chanho/UI/WBP_MainMenu.WBP_MainMenu:WidgetTree.'
report={}
def widget(name):
    result=u.find_object(None,root+name)
    if result is None:raise RuntimeError('Missing designer widget '+name)
    return result
entry=widget('Input_RoomName')
style=entry.get_editor_property('widget_style')
style.set_editor_property('foreground_color',u.SlateColor(specified_color=u.LinearColor(.88,.93,.97,1)))
style.set_editor_property('background_color',u.SlateColor(specified_color=u.LinearColor(.018,.038,.060,1)))
entry.set_editor_property('widget_style',style)
check=widget('Check_Mute');style=check.get_editor_property('widget_style')
for name in ('unchecked_image','unchecked_hovered_image','unchecked_pressed_image','checked_image','checked_hovered_image','checked_pressed_image'):
    brush=style.get_editor_property(name);size=brush.get_editor_property('image_size');size.set_editor_property('x',38.0);size.set_editor_property('y',38.0);brush.set_editor_property('image_size',size);style.set_editor_property(name,brush)
check.set_editor_property('widget_style',style)
slider=widget('Slider_Master');style=slider.get_editor_property('widget_style')
for name in ('normal_thumb_image','hovered_thumb_image','disabled_thumb_image'):
    brush=style.get_editor_property(name);size=brush.get_editor_property('image_size');size.set_editor_property('x',22.0);size.set_editor_property('y',34.0);brush.set_editor_property('image_size',size);style.set_editor_property(name,brush)
style.set_editor_property('bar_thickness',4.0);slider.set_editor_property('widget_style',style)
bp=u.load_asset('/Game/Chanho/UI/WBP_MainMenu')
u.BlueprintEditorLibrary.compile_blueprint(bp)
if not u.get_editor_subsystem(u.EditorAssetSubsystem).save_loaded_asset(bp):raise RuntimeError('Menu save failed')
u.log('CATCH MENU POLISH PASS')
