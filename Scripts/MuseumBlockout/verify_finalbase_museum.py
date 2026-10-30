import unreal as u
import json,os
HERE=os.path.dirname(os.path.abspath(__file__))
D=json.load(open(os.path.join(HERE,'museum_finalbase_layout.json'),encoding='utf8'))
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0]=='/Game/Maps/L_Museum_FinalBase_P01'
assert not level.is_in_play_in_editor()
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
blocked=[]
for p in D['checks']:
    x,y=p['xy']
    hit=u.SystemLibrary.capsule_trace_single_by_profile(world,u.Vector(x,y,100),u.Vector(x,y+1,100),42,88,'Pawn',False,[],u.DrawDebugTrace.NONE)
    if hit is not None:blocked.append(p['id'])
assert not blocked,str(blocked)
counts={tag:sum(tag in [str(t) for t in a.tags] for a in actors) for tag in ('Searchable','Hideable','ExitSocket','SearchSpawnCandidate','HideSpawnCandidate','ExitSpawnCandidate','VaultWindow')}
assert list(counts.values())==[14,8,2,28,12,4,4],str(counts)
for w in D['windows']:
    a,b=w['landing_a'],w['landing_b']
    assert u.SystemLibrary.capsule_trace_single_by_profile(world,u.Vector(*a,100),u.Vector(*b,100),42,88,'Pawn',False,[],u.DrawDebugTrace.NONE) is not None
for a,b in [((-200,400,110),(-200,900,110)),((250,0,110),(250,-700,110)),((0,-200,110),(-800,-200,110)),((0,-100,110),(800,-100,110))]:
    assert u.SystemLibrary.line_trace_single(world,u.Vector(*a),u.Vector(*b),u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],u.DrawDebugTrace.NONE) is not None
mats={}
for a in actors:
    if isinstance(a,u.StaticMeshActor):
        for m in a.static_mesh_component.get_materials():
            if m:mats[m.get_path_name()]=m
for m in mats.values():
    assert m.get_editor_property('shading_model')==u.MaterialShadingModel.MSM_DEFAULT_LIT,m.get_name()
    assert u.MaterialEditingLibrary.get_material_property_input_node(m,u.MaterialProperty.MP_EMISSIVE_COLOR) is None,m.get_name()
report=dict(status='PASS',clear_capsule_access_points=len(D['checks']),capsule_radius_cm=42,capsule_halfheight_cm=88,counts=counts,visibility_wall_rays_blocked=4,window_sills_block_normal_walk=4,default_lit_nonemissive_materials=len(mats),offline_geometry=D['validation'],runtime_status=D['runtime_status'],balance='Needs two-player chase tests')
json.dump(report,open(os.path.join(HERE,'museum_finalbase_unreal_validation.json'),'w',encoding='utf8'),indent=2)
u.log('FINAL BASE VALIDATION PASS '+json.dumps(report))
cam=next(a for a in actors if a.get_actor_label()=='CAM_FinalBase_Local')
project=u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
u.AutomationLibrary.take_high_res_screenshot(1500,1000,os.path.join(project,'..','MuseumFinalBase_Local.png'),camera=cam,delay=1,force_game_view=True)
