import unreal as u,os,sys
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.normpath(os.path.join(here,'../Eclipse')))
sys.path.insert(0,here)
import paint as p
from paint import expr,prop,begin,custom,finish,bind,lib,tools
p.P='/Game/Maps/Crown'
lib.make_directory(p.P)
def panel(name,shader):
    begin(name,True,True)
    u.MaterialEditingLibrary.set_material_usage(p.mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    m=custom(shader,{'Pos':expr('WorldPosition',-1000,0),'Tick':expr('Time',-1000,260)})
    bind(m,'EMISSIVE_COLOR')
    finish()
panel('Ribbons',"""
float a=atan2(Pos.y,Pos.x);
float stripe=frac(a*7.639437+Tick*.82);
float x=frac(stripe-abs(frac(Pos.z/75.)-.5)*.45);
float lamp=.5+.5*cos(a*6.-Tick*3.);
float3 blue=float3(.016,.39,.94);
float3 red=float3(1.,.019,.065);
float3 c=lerp(blue,red,smoothstep(-.16,.16,sin(a*2.+.01)));
float led=.57+.43*smoothstep(.09,.16,frac(Pos.z*.32));
return c*(.066+pow(x,4.)*.77+pow(lamp,5.)*1.4)*led+float3(1.,.59,.21)*pow(x,57.)*3.;
""")
panel('Tribune',"""
float2 cell=floor(Pos.xy/14.);
float seed=frac(sin(dot(cell,float2(12.9898,78.233)))*43758.54);
float f=sin(atan2(Pos.y,Pos.x)*3.+1.8*Tick);
float star=pow(saturate(.5+.5*sin(Tick*(2.+seed*3.)+seed*37.)),13.);
float3 colour=lerp(float3(.024,.47,1.),float3(1.,.044,.133),smoothstep(-.32,.32,Pos.y/2300.));
return (colour+.09)*(.04+star*2.6+pow(saturate(f),21.))*lerp(.53,1.6,seed);
""")
for name in ('TheCrown','Ovation','RingBell'):
    path=p.P+'/'+name
    if not lib.does_asset_exist(path):
        task=prop(u.AssetImportTask(),automated=True,filename=here+'/'+name+'.wav',destination_path=p.P,save=True,replace_existing=False)
        tools.import_asset_tasks([task])
    music=lib.load_asset(path)
    assert music
    music.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
    prop(music,looping=name=='TheCrown')
    lib.save_loaded_asset(music,False)
    u.log('CLUB: '+name+' '+str(music.get_editor_property('duration')))
les=u.get_editor_subsystem(u.LevelEditorSubsystem)
path=p.P+'/L_CrownArena'
if not lib.does_asset_exist(path):
    assert les.new_level(path)
    eas=u.get_editor_subsystem(u.EditorActorSubsystem)
    start=eas.spawn_actor_from_class(u.PlayerStart,u.Vector(-920,0,108),u.Rotator(0,0,0))
    start.set_actor_label('Ringside')
    base=eas.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,-34))
    base.static_mesh_component.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cylinder'))
    base.set_actor_scale3d(u.Vector(32,32,.58))
    base.static_mesh_component.set_material(0,u.load_asset('/Game/Maps/Eclipse/M_Ink'))
    base.set_actor_label('Arena floor')
    assert les.save_current_level()
u.log('CLUB: Crown assets ready')
