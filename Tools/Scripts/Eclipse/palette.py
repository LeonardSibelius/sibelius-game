import unreal as u,sys,os
here=os.path.dirname(__file__)
sys.path.insert(0,here)
import paint as p
from paint import *
lib.make_directory(P)
for args in [('Iron',(.018,.019,.032),.64,.29),('Dark',(.008,.011,.024),.15,.27),('Ink',(.012,.009,.022),.44,.119),('Gold',(.84,.427,.15),.74,.245),('Plum',(.158,.007,.032),.02,.59),('Stone',(.16,.158,.2),.32,.25),('Copper',(.14,.062,.048),.73,.275),('Cream',(.46,.382,.32),.08,.49),('Glass',(.016,.055,.082),.58,.13),('Amber',(1,.32,.042),0,0,14),('Room',(1,.416,.103),0,0,4.9),('Bulb',(1,.62,.23),0,0,45),('Rose',(1,.008,.106),0,0,16),('Blue',(.025,.12,1),0,0,11),('Ice',(.045,.85,1),0,0,9),('Ruby',(.71,.004,.085),0,0,2.35),('Star',(.95,.62,.36),0,0,6)]:
    flat(*args)
# Local UV effects for LED backdrop, world-space glass floor and chase ribbons.
def shader(name,code,lit=False):
    begin(name,not lit,True)
    m=custom("""float beat=pow(saturate(1.-frac(Tick*2.)),4.);float TAU=6.2831853;
    float3 warm=float3(1.,.28,.038),pink=float3(.85,.009,.17),cyan=float3(.024,.32,1.);
    """+code,{'Tick':expr('Time',-930,0),'Pos':expr('WorldPosition',-930,250),'Tex':expr('TextureCoordinate',-930,460)})
    bind(m,'EMISSIVE_COLOR')
    if lit:
        bind(rgb((.019,.014,.034),-290,360),'BASE_COLOR')
        bind(expr('Constant',-290,500,r=.43),'METALLIC')
        bind(expr('Constant',-290,620,r=.133),'ROUGHNESS')
    finish()
shader('Video',"""
float2 v=(Tex-.5)*float2(2.05,1.);
float r=max(.001,length(v)),a=atan2(v.y,v.x);
float pulse=.254+.009*beat;
float rim=abs(r-pulse),s=Tick*.32;
float w=sin(6.*a-s*4.+13.*r)+.6*sin(13.*a+3.*s+7.*r)+.34*sin(28.*a+2.*s-12.*r);
float3 hot=lerp(warm,pink,.44+.42*sin(2.*a+s));
float3 c=lerp(float3(.016,.002,.018),float3(.04,.002,.042),r);
float glow=exp(-rim*11.)*(1.+.3*w);
c+=glow*hot*(1.9+beat)*smoothstep(pulse-.007,pulse+.003,r);
c+=float3(1.,.54,.15)*(5.+2.*beat)*exp(-rim*260.);
c+=float3(.97,.32,.07)*exp(-abs(r-.32)*720.)*.85;
float tail=r*42.-s*7.+w*.8;
c+=hot*pow(abs(sin(tail)),16.)*.36*exp(-abs(r-.4)*3.)*smoothstep(.28,.5,r);
float2 grid=float2(a/TAU*310.,r*44.-4.*s);
float2 cell=floor(grid);
float id=frac(sin(dot(cell,float2(12.9898,78.233)))*43758.545);
c+=warm*smoothstep(.95,.998,id)*smoothstep(.29,.52,r)*pow(max(0.,1.-length(frac(grid)-.5)*2.),4.)*5.;
c*=.91+.09*sin(Tex.y*1700.);
return c;""")
shader('Floor',"""
float2 v=Pos.xy-float2(184.,0.);
float2 tile=abs(frac(v/95.+.5)-.5);
float r=length(v),a=atan2(v.y,v.x);
float w=.5+.5*sin(.014*r-Tick*3.14159+sin(4.*a+Tick)*1.7);
float3 tint=lerp(pink,cyan,.5+.5*cos(a*2.+Tick*.52));
float edge=smoothstep(.483,.50,max(tile.x,tile.y));
float wave=pow(w,6.);
float ring=exp(-abs(r-550.)*.39)+.5*exp(-abs(r-569.)*.57);
return tint*(edge*(.17+wave*1.7)+wave*.036+beat*.049)+warm*ring*3.;""",True)
shader('Pulse',"""
float ch=sin(Pos.y*.008+Pos.x*.006+Tick*3.14159);
return lerp(pink,cyan,.5+.5*ch)*(2.3+beat*3.7+pow(abs(ch),8.)*2.);""")
for name,col in [('Beam','float3(.065,.27,1.)'),('PinkBeam','float3(1.,.064,.29)')]:
    begin(name,True,True)
    prop(p.mat,blend_mode=u.BlendMode.BLEND_ADDITIVE)
    m=custom('float k=saturate(1.-abs(Tex.x-.5)*2./(.18+.82*Tex.y));return '+col+'*(1.6+1.2*pow(k,4.))*k*pow(1.-Tex.y,1.26)*(.83+.17*cos(Tick*12.56636));',{'Tex':expr('TextureCoordinate',-940,0),'Tick':expr('Time',-940,250)})
    bind(m,'EMISSIVE_COLOR');bind(expr('Constant',-330,300,r=.49),'OPACITY')
    finish()
if not lib.does_asset_exist(P+'/FirstLight'):
    task=prop(u.AssetImportTask(),automated=True,filename=here+'/FirstLight.wav',destination_path=P,save=True,replace_existing=False)
    tools.import_asset_tasks([task])
music=lib.load_asset(P+'/FirstLight')
assert music
music.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
prop(music,looping=True)
u.log("CLUB: seconds "+str(music.get_editor_property("duration")))
lib.save_loaded_asset(music,False)
u.log('CLUB: materials + music saved')


