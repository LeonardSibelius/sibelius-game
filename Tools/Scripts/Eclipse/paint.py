"""Eclipse. All generated packages are private to the preview."""
import unreal as u
P='/Game/Maps/Eclipse'
lib=u.EditorAssetLibrary
me=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def prop(o,**kwargs):
    for k,v in kwargs.items():o.set_editor_property(k,v)
    return o
def expr(t,x,y,**kw):
    return prop(me.create_material_expression(mat,getattr(u,'MaterialExpression'+t),x,y),**kw)
def bind(node,dst,port=''):
    assert me.connect_material_property(node,port,getattr(u.MaterialProperty,'MP_'+dst)),dst
def connect(a,b,pin,output=''):
    assert me.connect_material_expressions(a,output,b,pin),pin
def begin(name,unlit=False,two=False):
    global mat
    path=P+'/M_'+name
    mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('M_'+name,P,u.Material,u.MaterialFactoryNew())
    me.delete_all_material_expressions(mat)
    prop(mat,two_sided=two,shading_model=u.MaterialShadingModel.MSM_UNLIT if unlit else u.MaterialShadingModel.MSM_DEFAULT_LIT)
def finish():
    me.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
def rgb(c,x=-360,y=0):return expr('Constant3Vector',x,y,constant=u.LinearColor(*c,1))
def flat(name,col,metal=0,rough=.48,glow=0):
    begin(name,glow>0)
    if glow:bind(rgb([v*glow for v in col]),'EMISSIVE_COLOR')
    else:
        bind(rgb(col),'BASE_COLOR')
        bind(expr('Constant',-280,190,r=metal),'METALLIC')
        bind(expr('Constant',-280,310,r=rough),'ROUGHNESS')
    finish()
def custom(code,inputs,y=0):
    pins=[prop(u.CustomInput(),input_name=k) for k in inputs]
    m=expr('Custom',-420,y,inputs=pins,code=code,description="Eclipse",output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for k,n in inputs.items():connect(n,m,k)
    return m
