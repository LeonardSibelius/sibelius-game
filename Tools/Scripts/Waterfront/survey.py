import unreal as u, json, os
out=os.path.dirname(__file__)
def vec(v):return [round(i,3) for i in [v.x,v.y,v.z]]
def scan():
    if not u.get_editor_subsystem(u.LevelEditorSubsystem).load_level('/Game/Downtown_West/Maps/Demo_Environment'): raise RuntimeError("street")
    items=[]
    for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
        if not isinstance(a,u.StaticMeshActor):continue
        c=a.static_mesh_component
        if not c.static_mesh:continue
        p=a.get_actor_location();r=a.get_actor_rotation()
        mid,ext=a.get_actor_bounds(False)
        items.append([c.static_mesh.get_path_name().split('.')[0],vec(p),[round(i,3) for i in [r.roll,r.pitch,r.yaw]],vec(a.get_actor_scale3d()),vec(mid),vec(ext),[m.get_path_name().split('.')[0] if m else '' for m in c.get_editor_property('override_materials')],str(a.get_folder_path())])
    json.dump(items,open(out+'/street.json','w'))
    u.log('HARBOR survey '+str(len(items)))
scan()
