import os,sys,json,math,random
import unreal as u
from math import sin,cos,pi,atan2,hypot,degrees
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,here)
from paint import prop,P
V,R=u.Vector,u.Rotator
eas=u.get_editor_subsystem(u.EditorActorSubsystem)
les=u.get_editor_subsystem(u.LevelEditorSubsystem)
lib=u.EditorAssetLibrary
level=P+'/'+target
tag='EclipseVenue'
if lib.does_asset_exist(level):
    assert les.load_level(level)
    old=[a for a in eas.get_all_level_actors() if a.actor_has_tag(tag)]
    if not old:raise RuntimeError('Refusing to modify a map without the generator tag')
    assert eas.destroy_actors(old)
else:assert les.new_level(level)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0]==level
bounds={}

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
    a.set_folder_path('Eclipse/'+folder)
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
    if material in ['Amber','Bulb','Room','Rose','Blue','Beam','Ocean','Ice','Video','Disc','Line','Pulse','Sky','Veil','Star','Floor','Ruby','Laser','PinkBeam','Glass'] or name in ['Plane']:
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
        except Exception as ex:u.log_warning('CLUB: '+k+' '+str(ex)[:180])
def log(s):u.log('CLUB: '+s+'   actors='+str(count))

