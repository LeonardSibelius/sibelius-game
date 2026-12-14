"""Sibelius quay. All generated packages are private to the preview."""
import unreal as u
P='/Game/Developers/wpark/Waterfront'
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
    m=expr('Custom',-420,y,inputs=pins,code=code,description="Harbor light",output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for k,n in inputs.items():connect(n,m,k)
    return m
noise="""
struct HarborNoise {
 float h(float2 v) {
   float3 a=frac(v.xyx*float3(.1031,.1030,.0973));
   a+=dot(a,a.yzx+33.33);return frac((a.x+a.y)*a.z);
 }
 float n(float2 v){
   float2 i=floor(v),f=frac(v);f=f*f*(3.-2.*f);
   return lerp(lerp(h(i),h(i+float2(1,0)),f.x),lerp(h(i+float2(0,1)),h(i+1),f.x),f.y);
 }
 float fb(float2 v){
   return .51*n(v)+.26*n(v*2.14)+.13*n(v*4.35)+.069*n(v*8.86)+.03*n(v*18.3);
 }
};
HarborNoise q;
"""
def make():
    lib.make_directory(P)
    for args in [('Iron',(.025,.048,.074),.72,.27),('Brass',(.68,.32,.084),.78,.235),('Ivory',(.77,.635,.43),.11,.35),('Stone',(.14,.145,.16),.06,.46),('Tile',(.235,.158,.093),.16,.31),('Slate',(.052,.09,.105),.19,.22),('Velvet',(.31,.022,.043),.24,.27),('Copper',(.062,.19,.18),.64,.32),('Amber',(1,.405,.10),0,0,22),('Bulb',(1,.54,.21),0,0,64),('Blue',(.084,.73,1),0,0,13),('Rose',(1,.034,.14),0,0,22),('Room',(1,.471,.17),0,0,4.7),('Glass',(.06,.15,.2),.45,.135),('Dark',(.011,.017,.019),.12,.48)]:
        flat(*args)
    begin('Timber')
    t=expr('TextureSample',-720,0,texture=u.load_asset('/Game/HouseFurniture/Textures/T_AtticPlanks_A_Albedo'))
    mul=expr('Multiply',-310,0)
    connect(t,mul,'A','RGB');connect(rgb((.59,.42,.31),-690,390),mul,'B')
    bind(mul,'BASE_COLOR');bind(expr('Constant',-220,260,r=.32),'ROUGHNESS')
    finish()
    begin('Sunset',True,True)
    prop(mat,is_sky=True)
    sky=custom(noise+"""
float3 v=-normalize(Eye);
float3 sun=normalize(float3(1.,.028,.079));
float h=max(0.,v.z),a=max(0.,dot(v,sun)),r=length(v-sun);
float3 blue=lerp(float3(3.7,1.26,.89),float3(.54,.45,1.09),smoothstep(.01,.33,h));
blue=lerp(blue,float3(.052,.145,.45),smoothstep(.26,.82,h));
float3 color=blue+float3(3.8,1.52,.31)*pow(a,10.)+float3(13.,4.6,.82)*exp(-r*10.);
float2 p=v.xy/(h+.045)*float2(.55,1.4)+float2(Tick*.004,19.);
float billow=q.fb(p+q.fb(p*.54)*1.88);
float cloud=smoothstep(.45,.68,billow)*smoothstep(.02,.14,h);
float3 vapor=lerp(float3(4.6,1.6,.64),float3(.52,.29,.46),smoothstep(.45,.76,billow));
color=lerp(color,vapor*(.6+.88*a),cloud*.8);
color+=float3(4.,1.1,.28)*pow(a,3.)*smoothstep(.43,.54,billow)*(1.-smoothstep(.54,.62,billow))*smoothstep(.03,.16,h);
color+=float3(195.,104.,32.)*(1.-smoothstep(.031,.032,r));
color+=float3(.95,.4,.14)*pow(1.-saturate(abs(v.z)),16.);
float2 polar=normalize(v.xy+.00001);
float ridge=.015+.064*q.fb(polar*15.+11.)+.011*q.fb(polar*171.);
float cut=smoothstep(.0,.003,ridge-v.z);
color=lerp(color,float3(.58,.36,.54)+pow(a,8.)*float3(2.65,1.07,.33),cut);
color=lerp(color,float3(.19,.18,.29)+pow(a,9.)*float3(1.48,.53,.18),smoothstep(.0,.002,.043*q.fb(polar*33.)-v.z));
return color;
""",{'Eye':expr('CameraVectorWS',-980,0),'Tick':expr('Time',-980,290)})
    bind(sky,'EMISSIVE_COLOR')
    finish()
    begin('Lagoon',False,True)
    prop(mat,tangent_space_normal=False)
    pos=expr('WorldPosition',-1190,45)
    tm=expr('Time',-1190,280)
    normal=custom(noise+"""
float2 p=Pos.xy*.014;
float d=length(Pos.xy-Cam.xy);
float u=Tick*.62;
float2 a=float2(q.n(p*float2(.69,2.4)+float2(.23,-u)),q.n(p*float2(.75,3.2)+float2(u*.27,u*.77)));
float2 b=float2(q.n(p*float2(1.7,5.2)-u*.74),q.n(p*float2(2.8,4.9)+u*.95));
float2 swell=float2(sin(p.y*2.+p.x*.4+u),sin(p.y*1.37-p.x*.22-u));
float2 ripples=((a-.5)*.29+(b-.5)*.175+swell*.047)*float2(.68,1.)/(1.+d*.000058);
return normalize(float3(ripples,1.));
""",{'Pos':pos,'Tick':tm,'Cam':expr('CameraPositionWS',-1190,450)})
    bind(normal,'NORMAL')
    emit=custom("""
float3 v=-normalize(Eye);
float3 dir=reflect(v,N);
float d=length(Cam.xy-Pos.xy);
float g=max(0.,dot(dir,normalize(float3(1.,.028,.079))));
float f=pow(1.-saturate(-v.z),4.);
float3 sky=lerp(float3(.089,.24,.29),float3(.46,.28,.55),f);
sky+=float3(1.43,.395,.12)*pow(g,19.)*f;
sky+=float3(29.,10.,2.2)*pow(g,560.)*f;
float2 p=Pos.xy+dir.xy*max(0.,(-250.-Pos.y)/max(.01,dir.y));
float band=pow(saturate(.5+.5*cos((p.x+6450.)*.00523599)),12.);
float trail=saturate(dir.y*4.)*smoothstep(.02,.22,dir.z)*band*exp(-abs(Pos.y)*.00045);
return sky*(.28+.52*f)+float3(6.,1.79,.38)*trail;
""",{'Eye':expr('CameraVectorWS',-940,660),'N':normal,'Pos':pos,'Cam':expr('CameraPositionWS',-940,870)},510)
    bind(emit,'EMISSIVE_COLOR')
    bind(rgb((.013,.061,.07),-310,-490),'BASE_COLOR')
    bind(expr('Constant',-280,-340,r=.51),'METALLIC')
    bind(expr('Constant',-280,-211,r=.145),'ROUGHNESS')
    finish()
    u.log('HARBOR materials built')
if __name__=='__main__':make()
