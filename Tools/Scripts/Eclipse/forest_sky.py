import os,sys,unreal as u
here=os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,here)
sys.path.insert(0,os.path.normpath(os.path.join(here,'../Waterfront')))
import paint as p
from paint import expr,begin,bind,finish,custom,prop
from harbor_materials import noise
begin('ForestDusk',True,True)
prop(p.mat,is_sky=True)
sky=custom(noise+"""
float3 d=-normalize(Eye);
float3 sun=normalize(float3(.95106,-.30902,.128));
float h=max(d.z,0.), r=distance(d,sun), a=saturate(dot(d,sun));
float west=pow(a,5.);
float3 grad=lerp(float3(.96,.29,.31),float3(.191,.105,.349),smoothstep(.0,.33,h));
grad=lerp(grad,float3(.008,.02,.108),smoothstep(.21,.79,h));
grad+=float3(2.75,.87,.147)*west*exp(-h*5.)+float3(6.,1.82,.23)*exp(-r*9.);
float2 uv=d.xy/(h+.063)*float2(.53,1.66)+float2(Tick*.002,27.);
float f=q.fb(uv+q.fb(.64*uv)*1.97);
float clouds=smoothstep(.443,.646,f)*smoothstep(.01,.16,h);
float3 ink=lerp(float3(.166,.063,.169),float3(.038,.028,.096),smoothstep(.14,.64,h));
float3 ember=float3(1.61,.254,.095)*(.31+west*2.1)*smoothstep(.4,.5,f)*(1.-smoothstep(.5,.67,f));
float3 c=lerp(grad,ink+.112*west,clouds*.86)+ember*smoothstep(.03,.17,h);
c+=float3(76.,36.,7.)*(1.-smoothstep(.026,.027,r));
float2 cell=d.xy/(1.14+h)*377.;
float spark=smoothstep(.992,.999,q.h(floor(cell)))*(1.-smoothstep(0.,.23,length(frac(cell)-.5)));
c+=float3(1.16,1.32,1.7)*spark*smoothstep(.22,.75,h)*(1.-clouds);
float2 ridge=normalize(d.xy+.0001);
return lerp(c,float3(.102,.048,.139)+float3(.48,.171,.062)*west,smoothstep(0.,.006,.008+.073*q.fb(ridge*14.)+.009*q.fb(ridge*153.)-d.z));
""",{'Eye':expr('CameraVectorWS',-980,0),'Tick':expr('Time',-980,290)})
bind(sky,'EMISSIVE_COLOR')
finish()
u.log('CLUB: saved forest twilight sky')

# The posts and sky are batched at runtime. Explicitly cook the instanced shader variants.
for name in ('ForestDusk','Iron','Gold','Room','Bulb'):
    material=u.load_asset('/Game/Maps/Eclipse/M_'+name)
    assert material
    u.MaterialEditingLibrary.set_material_usage(material,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    u.MaterialEditingLibrary.recompile_material(material)
    assert u.EditorAssetLibrary.save_loaded_asset(material,False)
    u.log('CLUB: instance usage '+name+' '+str(material.get_editor_property('used_with_instanced_static_meshes')))
