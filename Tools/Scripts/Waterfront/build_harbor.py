"""Build only the private L_FirstLight preview. Run via UE 5.7 PythonScript commandlet."""
import os,sys,json,math,random
import unreal as u
from math import sin,cos,pi,atan2,hypot,degrees
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,here)
from harbor_materials import prop,P
V,R=u.Vector,u.Rotator
eas=u.get_editor_subsystem(u.EditorActorSubsystem)
les=u.get_editor_subsystem(u.LevelEditorSubsystem)
lib=u.EditorAssetLibrary
level=P+'/L_FirstLight'
tag='SibeliusHarborGenerated'
if lib.does_asset_exist(level):
    assert les.load_level(level)
    old=[a for a in eas.get_all_level_actors() if a.actor_has_tag(tag)]
    if not old:raise RuntimeError('Refusing to modify a map without the generator tag')
    assert eas.destroy_actors(old)
else:assert les.new_level(level)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0]==level
bounds=json.load(open(here+'/bounds.json'))
street=json.load(open(here+'/street.json'))
cache={}
count=0
rng=random.Random(17)
folder='Lighting'
def load(path):
    if path not in cache:
        cache[path]=u.load_asset(path)
        if not cache[path]:raise RuntimeError(path)
    return cache[path]
def mat(k):return load(k if k.startswith('/') else P+'/M_'+k)
def actor(cls,xyz,rot=(0,0,0),label=''):
    global count
    a=eas.spawn_actor_from_class(cls,V(*xyz),R(*rot))
    if not a:raise RuntimeError(str(cls))
    prop(a,tags=[tag])
    a.set_folder_path('First Light/'+folder)
    count+=1
    if label:a.set_actor_label(label)
    return a
def mesh(name,xyz,scale=1,yaw=0,material=None,solid=False,rot=None):
    path=bounds[name][0] if name in bounds else name if name.startswith('/') else '/Engine/BasicShapes/'+name
    m=load(path)
    s=(scale,)*3 if isinstance(scale,(float,int)) else scale
    a=actor(u.StaticMeshActor,xyz,rot if rot else (0,0,yaw),name.split('/')[-1])
    c=a.static_mesh_component
    c.set_static_mesh(m)
    a.set_actor_scale3d(V(*s))
    if not solid:a.set_actor_enable_collision(False)
    if material:c.set_material(0,mat(material))
    if material in ['Amber','Bulb','Room','Rose','Blue','Sunset','Lagoon'] or name in ['Plane']:
        c.set_cast_shadow(False)
    return c
def box(x,y,z,w,d,h,m='Iron',yaw=0,solid=False):
    return mesh('Cube',(x,y,z),(w/100,d/100,h/100),yaw,m,solid)
def cylinder(x,y,z,r,h,m,solid=False):
    return mesh('Cylinder',(x,y,z),(r/50,r/50,h/100),0,m,solid)
def orb(x,y,z,r,m='Bulb',ratio=1):
    return mesh('Sphere',(x,y,z),(r/50,r/50,r*ratio/50),0,m)
def rod(a,b,diam,m):
    x,y,z=[j-i for i,j in zip(a,b)]
    length=math.sqrt(x*x+y*y+z*z)
    return mesh('Cube',[(i+j)/2 for i,j in zip(a,b)],(length/100,diam/100,diam/100),0,m,rot=(0,degrees(atan2(z,hypot(x,y))),degrees(atan2(y,x))))
def light(x,y,z,strength=1900,radius=620,color=(1,.48,.17)):
    c=actor(u.PointLight,(x,y,z)).get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_light_color(u.LinearColor(*color,1))
    prop(c,intensity=strength,attenuation_radius=radius,source_radius=18.,cast_shadows=False)
    return c
def text(x,y,z,s,size,glow='Bulb',yaw=-90):
    c=actor(u.TextRenderActor,(x,y,z),(0,0,yaw),s).get_component_by_class(u.TextRenderComponent)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    c.set_vertical_alignment(u.VerticalTextAligment.EVRTA_TEXT_CENTER)
    c.set_world_size(size)
    c.set_text(s)
    c.set_text_render_color(u.Color(250,218,132,255))
def setting(o,**kw):
    for k,v in kw.items():
        try: o.set_editor_property(k,v)
        except Exception as ex:u.log_warning('HARBOR '+k+' '+str(ex)[:180])
def log(s):u.log('HARBOR '+s+'   actors='+str(count))

mesh('Sphere',(0,0,0),3200,material='Sunset')
sun=actor(u.DirectionalLight,(0,0,5800),(0,-6.4,-178.4)).get_component_by_class(u.DirectionalLightComponent)
sun.set_mobility(u.ComponentMobility.MOVABLE)
sun.set_light_color(u.LinearColor(1,.53,.255,1))
setting(sun,intensity=9.8,light_source_angle=2.0,atmosphere_sun_light=False)
sky=actor(u.SkyLight,(0,0,1800)).get_component_by_class(u.SkyLightComponent)
sky.set_mobility(u.ComponentMobility.MOVABLE)
setting(sky,intensity=1.54,sky_distance_threshold=95000.,lower_hemisphere_is_black=False)
fill=actor(u.DirectionalLight,(0,0,5700),(0,-33,113)).get_component_by_class(u.DirectionalLightComponent)
fill.set_mobility(u.ComponentMobility.MOVABLE)
fill.set_light_color(u.LinearColor(.44,.62,1.,1))
setting(fill,intensity=3.8,cast_shadows=False,atmosphere_sun_light=False)
fog=actor(u.ExponentialHeightFog,(0,0,-50)).get_component_by_class(u.ExponentialHeightFogComponent)
setting(fog,fog_density=.009,fog_height_falloff=.16,fog_inscattering_luminance=u.LinearColor(.81,.47,.56,1),start_distance=1350.,fog_cutoff_distance=120000.,fog_max_opacity=.78)
pp=actor(u.PostProcessVolume,(0,0,11000))
prop(pp,unbound=True)
settings=pp.get_editor_property('settings')
for k,v in dict(auto_exposure_min_brightness=2.45,auto_exposure_max_brightness=2.45,auto_exposure_bias=0.,bloom_intensity=.53,bloom_threshold=1.,vignette_intensity=.28,motion_blur_amount=.08,lens_flare_intensity=.15,screen_space_reflection_quality=85.,lumen_reflection_quality=2.).items():
    setting(settings,**{'override_'+k:True,k:v})
prop(pp,settings=settings)
folder='Lagoon'
mesh('Plane',(0,0,-144),1500,material='Lagoon')
actor(u.PlayerStart,(-6450,-4470,105),(0,0,35),'West Pier arrival')
log('lighting')
exec(compile(open(here+'/quay.py',encoding='utf-8-sig').read(),here+'/quay.py','exec'))
log('saving')
assert les.save_current_level()
log('saved '+level)
