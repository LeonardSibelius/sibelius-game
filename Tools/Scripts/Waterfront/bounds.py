import os,json,unreal as u
out=os.path.dirname(__file__)
result={}
for group in ['Vehicles/VOL16_Boats','Downtown_West/Assets','ElvenArchitecture/Meshes','Scene_Banquet/Assets/Megascans/3D_Plants','ModularHouses']:
 for f in u.EditorAssetLibrary.list_assets('/Game/'+group):
    n=f.split('.')[-1]
    if not n.startswith('SM_'):continue
    if group.startswith('Scene_') and 'Palm' not in n:continue
    if group.startswith('Elven') and not any(i in n for i in ['_big','Rock','_Tree']):continue
    if group.startswith('Modular') and 'House' not in n:continue
    m=u.load_asset(f)
    if not isinstance(m,u.StaticMesh):continue
    b=m.get_bounds()
    def vec(v):return [round(i,2) for i in [v.x,v.y,v.z]]
    result[n]=[f.split('.')[0],vec(b.origin),vec(b.box_extent),[str(m.get_material(i).get_name()) if m.get_material(i) else None for i in range(m.get_num_sections(0))]]
json.dump(result,open(out+'/bounds.json','w'))
u.log("HARBOR bounds "+str(len(result)))
