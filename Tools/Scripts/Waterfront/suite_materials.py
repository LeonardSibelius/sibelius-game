"""Private hotel finishes and animated celestial sky. Run with UE 5.7 Python."""
import sys, os
sys.path.insert(0,os.path.dirname(__file__))
import unreal as u
import harbor_materials as m
from harbor_materials import begin,finish,prop,expr,custom,bind,noise,flat
m.P='/Game/SibeliusSuite'
m.lib.make_directory(m.P)
flat('Midnight',(.013,.043,.081),.26,.37)
flat('Gold',(.84,.47,.14),.76,.25)
flat('Porcelain',(.81,.64,.43),.13,.27)
flat('Teal',(.019,.145,.148),.08,.52)
flat('Topaz',(1,.43,.105),0,0,9.)
flat('Pearl',(.16,.78,1.),0,0,4.)
flat('Inlay',(1.,.53,.16),0,0,1.65)
begin('Orbit',True,True)
prop(m.mat,is_sky=True)
sky=custom(noise+"""
float3 d=-normalize(Eye);
float t=Tick*.014;
float2 hor=normalize(d.xy+.00001);
float3 col=lerp(float3(.61,.265,.36),float3(.041,.089,.217),smoothstep(-.04,.18,d.z));
col=lerp(col,float3(.0028,.005,.028),smoothstep(.13,.59,d.z));
float2 p=float2(atan2(d.y,d.x),asin(clamp(d.z,-.999,.999)));
float star=0.;
[unroll] for(int i=0;i<3;i++){
 float2 z=p*(i==0?58.:i==1?122.:220.);
 float2 id=floor(z);
 float r=q.h(id+float(i)*47.);
 float2 v=frac(z)-.17-.66*float2(q.h(id+7.1),q.h(id-3.4));
 star+=step(.865,r)*exp(-dot(v,v)*(i==0?313.:i==1?82.:31.))*(.72+.28*sin(135.*t+411.*r))*(i==0?4.:i==1?.85:.31);
}
float2 a=float2(p.x*2.,p.y*2.7);
float neb=q.fb(a*1.86+q.fb(a*3.+t*.19)*2.);
float trail=abs(p.y-.49+.26*sin(p.x*2.+.7)+.145*(neb-.5));
col+=float3(.215,.076,.32)*exp(-trail*6.)*neb*neb*3.;
col+=float3(.19,.49,.66)*exp(-trail*26.)*pow(neb,4.)*5.;
col+=float3(.91,.92,1.)*star*smoothstep(.025,.31,d.z);
float wave=.202+.086*sin(p.x*4.+t)+.073*sin(p.x*7.-1.3*t)+.04*q.fb(float2(p.x*8.,t));
float band=p.y-wave;
float ribbons=pow(q.n(float2(119.*p.x+3.*q.n(a+t),t*2.)),1.65);
float aur=exp(-abs(band)*(band>0.?10.:95.))*(.28+.72*q.fb(float2(p.x*21.,t))+.45*ribbons);
col+=lerp(float3(.018,.62,.47),float3(.156,.19,.56),saturate(band*8.))*aur*smoothstep(.02,.17,d.z);
// A brief meteor at irregular positions above the valley.
float phase=Tick*.11;
float life=frac(phase)*6.;
if(life<1.){
 float2 head=float2(-.46+.83*life,.55-.291*life)+float2(.3,.14)*(q.h(floor(phase).xx)-.5);
 float2 rel=p-head;
 float2 axis=normalize(float2(.83,-.291));
 float along=dot(axis,rel), across=dot(float2(-axis.y,axis.x),rel);
 float tail=exp(-abs(across)*1020.)*exp(-abs(along)*13.)*step(along,0.);
 col+=float3(.66,.92,1.)*(tail*4.+exp(-dot(rel,rel)*27000.)*7.)*sin(life*3.14159);
}
float3 planet=normalize(float3(1.,.046,.209));
float3 right=normalize(cross(float3(0,0,1),planet));
float3 up=cross(planet,right);
float2 xy=float2(dot(d,right),dot(d,up))/.151;
float2 rot=float2(.936*xy.x+.352*xy.y,-.352*xy.x+.936*xy.y);
float rad=length(xy);
if(dot(planet,d)>.73){
 float2 rp=rot*float2(1.,4.8);
 float rr=length(rp);
 float fine=.26+.51*q.n(float2(rr*134.,41.))+.23*sin(rr*310.);
 float rings=smoothstep(1.19,1.32,rr)*(1.-smoothstep(2.22,2.27,rr))*(.44+.56*fine);
 rings*=1.-.95*smoothstep(1.73,1.74,rr)*(1.-smoothstep(1.79,1.81,rr));
 rings+=.6*exp(-abs(rr-2.37)*134.);
 float3 gold=float3(1.18,.76,.49)*(.59+.41*saturate(-rot.x+.36));
 if(rot.y>=0.)col=lerp(col,gold,rings);
 col+=float3(.083,.31,.54)*exp(-abs(rad-1.)*8.);
 if(rad<1.){
   float3 normal=float3(xy,sqrt(saturate(1.-rad*rad)));
   float diffuse=saturate(dot(normal,normalize(float3(-.81,.56,.12))));
   float2 lat=float2(rot.x*2.+t*.4,rot.y*11.);
   float n=q.fb(lat+q.fb(lat*1.6)*.73);
   float3 gas=lerp(float3(.31,.153,.295),float3(1.62,.95,.64),smoothstep(.15,.75,n));
   gas+=float3(.26,.19,.12)*q.n(lat*float2(1.,11.));
   float3 disk=gas*(.067+1.28*pow(diffuse,.72))+float3(.018,.048,.11);
   disk+=pow(rad,12.)*float3(.32,.79,.97)*(.24+diffuse);
   col=lerp(col,disk,saturate((1.-rad)*230.));
 }
 if(rot.y<0.)col=lerp(col,gold,rings*.9);
}
float haze=pow(saturate(dot(d,normalize(float3(1,-.52,0)))),18.);
col+=float3(1.8,.59,.16)*haze*exp(-12.*abs(d.z));
float fog=exp(-abs(d.z)*15.);
col+=float3(.18,.12,.19)*fog;
[unroll] for(int j=0;j<3;++j){
 float ridge=.059-.057*j+.146*(q.fb(hor*float(j*4+6)+j*5.)-.5)+.017*q.fb(hor*135.);
 float3 stone=lerp(float3(.17,.119,.23),float3(.023,.037,.086),j*.5)+haze*float3(.65,.24,.09)*(1.-j*.35);
 col=lerp(col,stone,smoothstep(0.,.002,ridge-d.z));
}
// Small strings of inhabited windows following the folds of the valley.
if(d.z<.015){
 float2 uv=float2(p.x,p.y);
 float valley=q.fb(uv*float2(6.,22.));
 float bank=-.05-.046*q.fb(uv*float2(11.,2.));
 float range=smoothstep(.0,.034,bank-d.z)*(1.-smoothstep(.14,.39,-d.z));
 float2 cell=uv*float2(202.,317.);
 float2 id=floor(cell);
 float2 v=frac(cell)-.5+.58*(float2(q.h(id+7.),q.h(id-11.))-.5);
 float lit=step(.55,q.h(id))*smoothstep(.38,.63,valley);
 float lamps=exp(-dot(v,v)*23.)*lit*(.85+.15*sin(257.*q.h(id)+43.*t));
 float roads=exp(-abs(d.z+.167+sin(p.x*13.)*.024+.053*(valley-.5))*610.);
 col+=range*(float3(2.3,1.07,.39)*(lamps+.21*roads)+float3(.22,.104,.09)*valley*valley);
 col=lerp(col,float3(.004,.012,.033),smoothstep(.15,.6,-d.z));
}
// First light on the ring plane, driven by the suite's own material instance.
float sunDist=length(d-normalize(float3(1.,-.312,.163)));
float3 morning=lerp(float3(1.95,.80,.37),float3(.135,.49,.92),smoothstep(.025,.5,d.z));
morning+=float3(1.,.68,.33)*(1.3*exp(-sunDist*5.)+9.*(1.-smoothstep(.034,.036,sunDist)));
float dawnSky=smoothstep(.03,.12,d.z);
float3 dawn=col*float3(.59,.45,.49)+.57*morning*(.14+.86*dawnSky);
col=lerp(col,dawn,saturate(Dawn));
return col;
""",{'Eye':expr('CameraVectorWS',-880,0),'Tick':expr('Time',-880,280),'Dawn':expr('ScalarParameter',-880,470,parameter_name='Morning',default_value=0.)})
bind(sky,'EMISSIVE_COLOR')
finish()
begin('Stone')
vein=custom(noise+"""
float2 uv=Pos.xy*.007+float2(Pos.z,Pos.z)*.005;
float2 grid=abs(frac(uv/.63)-.5);
float n=q.fb(uv*1.45+q.fb(uv*2.6));
float v=abs(n-.48);
float3 c=lerp(float3(.011,.033,.054),float3(.11,.215,.235),smoothstep(.32,.77,n));
c+=float3(.25,.29,.28)*exp(-v*116.);
return lerp(c,float3(.49,.284,.106),smoothstep(.492,.497,max(grid.x,grid.y)));
""",{'Pos':expr('WorldPosition',-890,0)})
bind(vein,'BASE_COLOR')
bind(expr('Constant',-250,280,r=.22),'ROUGHNESS')
bind(expr('Constant',-250,145,r=.32),'METALLIC')
finish()
for style in ('Gold','Midnight','Porcelain','Teal','Topaz','Pearl','Inlay','Stone'):
    inst=m.lib.load_asset(m.P+'/M_'+style)
    inst.set_editor_property('used_with_instanced_static_meshes',True)
    m.me.recompile_material(inst)
    assert m.lib.save_loaded_asset(inst,False)
u.log('HOTEL suite materials ready')

