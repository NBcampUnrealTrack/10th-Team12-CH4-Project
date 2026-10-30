"""Create the editable final-map foundation from museum_finalbase_layout.json.
Editor preset only: runtime interaction, role checks and randomization belong to gameplay.
"""
import unreal as u
import os,json
HERE=os.path.dirname(os.path.abspath(__file__))
MAP='/Game/Maps/L_Museum_FinalBase_P01'
OWNER='MuseumFinalBase_P01'

def main():
    with open(os.path.join(HERE,'museum_finalbase_layout.json'),encoding='utf8') as f:D=json.load(f)
    level=u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
    if level.is_in_play_in_editor():raise RuntimeError('Stop PIE first')
    if u.EditorLoadingAndSavingUtils.get_dirty_map_packages() or u.EditorLoadingAndSavingUtils.get_dirty_content_packages():raise RuntimeError('Save existing edits before building')
    if assets.does_asset_exist(MAP):
        if not level.load_level(MAP):raise RuntimeError('Cannot open target')
        old=[a for a in actors.get_all_level_actors() if OWNER in [str(t) for t in a.tags]]
        if not old:raise RuntimeError('Target is not owned by this generator')
        for a in old:actors.destroy_actor(a)
    elif not level.new_level(MAP,False):raise RuntimeError('Cannot create map')
    mesh={n:u.load_asset('/Engine/BasicShapes/'+n+'.'+n) for n in ('Cube','Cylinder','Sphere')}
    mats={n:u.load_asset('/Game/MuseumTest/Materials/M_Test_'+n) for n in ('Floor','Wall','Dark','Wood','Metal','Blue','Red','Plant','Skin','Gem','VaultMarker')}
    palette={'Public':(.24,.215,.18),'Archive':(.17,.21,.22),'Staff':(.21,.23,.25),'Stone':(.30,.29,.26)}
    assets.make_directory('/Game/MuseumFinalBase/Materials')
    for name,rgb in palette.items():
        path='/Game/MuseumFinalBase/Materials/M_'+name
        mat=u.load_asset(path)
        if not mat:
            mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_'+name,'/Game/MuseumFinalBase/Materials',u.Material,u.MaterialFactoryNew())
            mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_DEFAULT_LIT)
            e=u.MaterialEditingLibrary.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-200,0)
            e.set_editor_property('constant',u.LinearColor(*rgb,1))
            u.MaterialEditingLibrary.connect_material_property(e,'',u.MaterialProperty.MP_BASE_COLOR)
            r=u.MaterialEditingLibrary.create_material_expression(mat,u.MaterialExpressionConstant,-200,120);r.set_editor_property('r',.85)
            u.MaterialEditingLibrary.connect_material_property(r,'',u.MaterialProperty.MP_ROUGHNESS)
            u.MaterialEditingLibrary.recompile_material(mat);assets.save_loaded_asset(mat)
        mats[name]=mat
    if any(m is None for m in mats.values()):raise RuntimeError('Missing physical material')
    stats={'mesh_actors':0,'search_roots':0,'hide_roots':0}
    def spawn(cls,name,pos,folder,tags=(),rot=None):
        a=actors.spawn_actor_from_class(cls,u.Vector(*pos),rot or u.Rotator())
        if not a:raise RuntimeError('Spawn failed '+name)
        a.set_actor_label(name);a.set_folder_path('MuseumFinalBase/'+folder)
        a.tags=[u.Name(OWNER),u.Name(name)]+[u.Name(t) for t in tags]
        return a
    def shape(name,x,y,z,w,d,h,mat='Wall',kind='Cube',collision=False,folder='Props',tags=(),yaw=0):
        a=spawn(u.StaticMeshActor,name,(x,y,z),folder,tags,u.Rotator(yaw=yaw))
        c=a.static_mesh_component;c.set_static_mesh(mesh[kind]);c.set_material(0,mats[mat])
        a.set_actor_scale3d(u.Vector(w/100,d/100,h/100));c.set_collision_profile_name('BlockAll' if collision else 'NoCollision')
        stats['mesh_actors']+=1
        return a
    def point(name,xy,folder,tags=(),yaw=0):return spawn(u.TargetPoint,name,(xy[0],xy[1],0),folder,tags,u.Rotator(yaw=yaw))
    shape('Floor_Structural',0,0,-10,5000,4200,20,'Floor',collision=True,folder='Architecture/Floors')
    for z in D['zones']:
        x0,y0,x1,y1=z['bounds']
        shape('Floor_'+z['id'],(x0+x1)/2,(y0+y1)/2,1,x1-x0,y1-y0,2,z['style'],folder='Architecture/Floors',tags=('Zone_'+z['id'],))
        point('Zone_'+z['id'],[(x0+x1)/2,(y0+y1)/2],'Design/Zones',('ZoneAnchor',z['purpose']))
    for w in D['walls']:
        shape('Wall_'+w['id'],w['x'],w['y'],80,w['w'],w['d'],160,'Wall',collision=True,folder='Architecture/Walls')
    for door in D['door_checks']:
        if not door['id'].startswith('Envelope'):point('Door_'+door['id'],door['xy'],'Design/DoorwayChecks',('DoorwayClearance',))

    # Fewer bespoke landmarks instead of identical pedestals in every room.
    for p in D['props']:
        ident,x,y,w,d,h=p['id'],p['x'],p['y'],p['w'],p['d'],p['h'];kind=p['kind'];folder='Props/Landmarks/'+ident
        rootmat='Dark' if kind in ('Shelf','Screen') else ('Wood' if kind in ('Workbench','Counter','Control','Bench') else 'Metal')
        shape(ident+'_Body',x,y,h/2,w,d,h,rootmat,collision=True,folder=folder,tags=('PropGroup_'+ident,'ArtPlaceholder'))
        if kind=='Hero':
            shape(ident+'_StoneBase',x,y,48,245,245,96,'Wall','Cylinder',folder=folder)
            shape(ident+'_Rim',x,y,101,255,255,8,'Metal','Cylinder',folder=folder)
            a=shape(ident+'_StoryGem',x,y,151,80,80,95,'Gem',folder=folder,tags=('StoryProp_NoPickup',))
            a.set_actor_rotation(u.Rotator(pitch=20,yaw=45,roll=15),False)
        elif kind=='Sculpture':
            shape(ident+'_Plinth',x,y,25,155,155,50,'Wall','Cylinder',folder=folder)
            a=shape(ident+'_Art',x,y,125,85,85,100,'Metal',folder=folder);a.set_actor_rotation(u.Rotator(yaw=30,roll=20),False)
        elif kind=='Shelf':
            for dz in (12,65,118,168):shape(ident+'_Shelf_'+str(dz),x,y,dz,w+12,d+8,8,'Metal',folder=folder)
            for dy in (-d/2+18,d/2-18):
                for dz in (37,91,145):shape(ident+'_Crate_'+str(dy)+str(dz),x,y+dy,dz,w-8,65,40,'Wood',folder=folder)
        elif kind in ('Case','Hero'):
            shape(ident+'_Felt',x,y,h+4,w-14,d-14,7,'Archive',folder=folder)
            shape(ident+'_StoryExhibit',x,y,h+27,35,35,40,'Gem',folder=folder,tags=('StoryProp_NoPickup',),yaw=35)
        elif kind=='Control':
            shape(ident+'_Monitor',x,y+15,h+32,95,22,64,'Dark',folder=folder)
            shape(ident+'_Screen',x,y+2,h+33,80,3,48,'Blue',folder=folder)
        elif kind=='Screen':shape(ident+'_Panel',x,y,h/2,w-12,d+3,h-14,'Staff',folder=folder)

    for slot in D['search_candidates']:
        ident,x,y=slot['id'],slot['x'],slot['y'];role=slot['role'];folder='Props/Search/'+ident
        point('Socket_'+ident,[x,y],'Sockets/Search',('SearchSpawnCandidate','Group_'+str(slot['group']),'AllowedRole_'+role,'Zone_'+slot['zone']))
        point('Access_'+ident,slot['access'],'Sockets/SearchAccess',('SearchAccess',ident))
        if not slot['active']:continue
        root=shape(ident+'_Body',x,y,43,130,85,86,'Metal',collision=True,folder=folder,tags=('Searchable','AllowedRole_'+role,'LootPool_'+role,ident))
        shape(ident+'_Top',x,y,89,140,94,8,'Wood',folder=folder)
        for dz in (20,44,68):
            shape(ident+'_Drawer_'+str(dz),x,y-45,dz,114,5,19,'Staff',folder=folder)
            shape(ident+'_Handle_'+str(dz),x,y-50,dz+3,32,8,4,'Metal',folder=folder)
        shape(ident+'_RolePlate',x,y-49,76,70,4,13,'Blue' if role=='Police' else 'Red',folder=folder)
        stats['search_roots']+=1
    for slot in D['hide_candidates']:
        ident,x,y=slot['id'],slot['x'],slot['y'];folder='Props/Hide/'+ident
        point('Socket_'+ident,[x,y],'Sockets/Hide',('HideSpawnCandidate','Zone_'+slot['zone']))
        point('Access_'+ident,slot['access'],'Sockets/HideAccess',('HideAccess',ident))
        if not slot['active']:continue
        cabinet=slot['kind']=='Cabinet';height=172 if cabinet else 120
        shape(ident+'_Body',x,y,height/2,125,105,height,'Metal',kind='Cube' if cabinet else 'Cylinder',collision=True,folder=folder,tags=('Hideable',ident,'ArtPlaceholder'))
        if cabinet:
            for dx in (-30,30):
                shape(ident+'_Door_'+str(dx),x+dx,y-55,88,56,5,152,'Staff',folder=folder)
                shape(ident+'_Handle_'+str(dx),x+dx/3,y-60,88,5,8,28,'Dark',folder=folder)
        else:
            shape(ident+'_Lid',x,y,124,134,114,12,'Staff','Cylinder',folder=folder)
            shape(ident+'_Handle',x,y,135,30,14,10,'Dark',folder=folder)
        stats['hide_roots']+=1
    for e in D['exits']:
        x,y=e['x'],e['y'];horizontal=e['axis']=='Y';active=e['active']
        shape(e['id']+'_Door' if active else e['id']+'_WallCover',x,y,80,240 if horizontal else 50,50 if horizontal else 240,160,'Blue' if active else 'Wall',collision=True,folder='Architecture/Exits/'+e['id'],tags=('ExitSocket' if active else 'InactiveExitCover',e['id']))
        point('Socket_'+e['id'],[x,y],'Sockets/Exits',('ExitSpawnCandidate',e['id'],'PreviewActive' if active else 'PreviewInactive'))
        point('Access_'+e['id'],e['access'],'Sockets/ExitAccess',('ExitAccess',e['id']))
    for w in D['windows']:
        ident,x,y=w['id'],w['x'],w['y'];vertical=w['axis']=='X';folder='Architecture/Vaults/'+ident
        shape(ident+'_Sill',x,y,42,54 if vertical else 200,200 if vertical else 54,84,'VaultMarker',collision=True,folder=folder,tags=('VaultWindow','AllowedRole_Thief','RuntimeVault_NotConnected',ident))
        shape(ident+'_Cap',x,y,88,68 if vertical else 208,208 if vertical else 68,10,'VaultMarker',folder=folder)
        for sign in (-1,1):shape(ident+'_Jamb_'+str(sign),x if vertical else x+sign*90,y+sign*90 if vertical else y,123,64 if vertical else 20,20 if vertical else 64,78,'Metal',folder=folder)
        for suffix,p,yaw in [('A',w['landing_a'],0 if vertical else 90),('B',w['landing_b'],180 if vertical else -90)]:
            point(ident+'_Landing_'+suffix,p,'Sockets/VaultLandings',('VaultLanding',ident,'AllowedRole_Thief'),yaw)
            shape(ident+'_FloorMarker_'+suffix,p[0],p[1],2,55,65,3,'VaultMarker',folder='Design/VaultMarkers')
    for role,p in D['spawns'].items():
        point('Spawn_'+role,p,'Sockets/Spawns',('RoleSpawn',role))
        if role=='Thief':spawn(u.PlayerStart,'PlayerStart_Prototype',(p[0],p[1],100),'Sockets/Spawns')
        # Static silhouette only. Replace with the team's network character.
        folder='Props/ScaleReferences/'+role
        for dx in (-16,16):shape(role+'_Shoe_'+str(dx),p[0]+dx,p[1]-6,12,26,37,24,'Dark',folder=folder)
        shape(role+'_Torso',p[0],p[1],76,64,45,83,'Blue' if role=='Police' else 'Red','Cylinder',folder=folder)
        shape(role+'_Head',p[0],p[1]-5,135,55,53,52,'Skin','Sphere',folder=folder)
        shape(role+'_Hair',p[0],p[1]+3,153,57,52,17,'Dark','Sphere',folder=folder)

    for ix,x in enumerate((-1875,-625,625,1875)):
        for iy,y in enumerate((-1400,0,1400)):
            a=spawn(u.PointLight,'CeilingLight_%d_%d'%(ix,iy),(x,y,650),'Lighting/Primary',('Museum_MainLight',))
            c=a.point_light_component;c.set_mobility(u.ComponentMobility.MOVABLE);c.set_editor_property('intensity_units',u.LightUnits.LUMENS)
            c.set_intensity(3000);c.set_attenuation_radius(1550);c.set_cast_shadows(True)
    a=spawn(u.PointLight,'JewelHallLight',(50,150,600),'Lighting/Primary',('Museum_MainLight',))
    c=a.point_light_component;c.set_mobility(u.ComponentMobility.MOVABLE);c.set_editor_property('intensity_units',u.LightUnits.LUMENS);c.set_intensity(1800);c.set_attenuation_radius(900);c.set_cast_shadows(True)
    def camera(name,target,width,active=False):
        a=spawn(u.CameraActor,name,(target[0],target[1]-1632,3500),'Cameras',rot=u.Rotator(pitch=-65,yaw=90))
        c=a.camera_component;c.set_editor_property('projection_mode',u.CameraProjectionMode.ORTHOGRAPHIC)
        c.set_editor_property('ortho_width',float(width));c.set_editor_property('aspect_ratio',1.5);c.set_editor_property('constrain_aspect_ratio',True)
        if active:a.set_editor_property('auto_activate_for_player',u.AutoReceiveInput.PLAYER0)
        return a
    overview=camera('CAM_FinalBase_Overview',(0,0),5900)
    camera('CAM_FinalBase_Local',D['spawns']['Thief'],1800,True)
    pp=spawn(u.PostProcessVolume,'PP_FixedExposure',(0,0,0),'Lighting')
    pp.set_editor_property('unbound',True);s=pp.get_editor_property('settings')
    for k,v in [('override_auto_exposure_apply_physical_camera_exposure',True),('auto_exposure_apply_physical_camera_exposure',False),('override_auto_exposure_method',True),('auto_exposure_method',u.AutoExposureMethod.AEM_MANUAL),('override_auto_exposure_bias',True),('auto_exposure_bias',0.0),('override_bloom_intensity',True),('bloom_intensity',0.0)]:s.set_editor_property(k,v)
    pp.set_editor_property('settings',s)
    assert stats['search_roots']==14 and stats['hide_roots']==8
    if not level.save_current_level():raise RuntimeError('Map save failed')
    report=dict(map=MAP,search_candidates=28,hide_candidates=12,exit_candidates=4,preview_active_exits=2,vaults=4,wall_segments=len(D['walls']),stats=stats,runtime_status=D['runtime_status'])
    with open(os.path.join(HERE,'museum_finalbase_build.json'),'w',encoding='utf8') as f:json.dump(report,f,indent=2)
    u.log('FINAL BASE BUILD COMPLETE '+json.dumps(report))
    project=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
    u.AutomationLibrary.take_high_res_screenshot(2100,1400,os.path.join(project,'..','MuseumFinalBase_Overview.png'),camera=overview,delay=1,force_game_view=True)

main()
