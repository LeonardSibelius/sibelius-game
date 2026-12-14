import os
target='L_Eclipse'
exec(open(os.path.join(os.path.dirname(__file__),'venue.py'),encoding='utf-8-sig').read())
# X is the axis from the doors to the DJ. Measurements in cm.
folder='Shell'
actor(u.PlayerStart,(-920,0,110),(0,0,0),'Arrival')
pp=actor(u.PostProcessVolume,(0,0,300))
prop(pp,unbound=True)
settings=pp.get_editor_property('settings')
for k,v in dict(auto_exposure_min_brightness=1.2,auto_exposure_max_brightness=1.2,auto_exposure_bias=0.,bloom_intensity=.48,bloom_threshold=1.,vignette_intensity=.35,motion_blur_amount=.08,lens_flare_intensity=.08,lumen_reflection_quality=2.,screen_space_reflection_quality=92.).items():
    setting(settings,**{'override_'+k:True,k:v})
prop(pp,settings=settings)
box(0,0,-49,3300,2840,98,'Ink',solid=True)
box(0,0,1110,3300,2840,56,'Dark',solid=True)
for side in [-1,1]:
    box(0,side*1400,530,3260,60,1120,'Dark',solid=True)
    box(side*1615,0,530,55,2800,1120,'Iron',solid=True)
    for x in range(-1500,1600,120):
        box(x,side*1355,552,66,55,1080,'Plum',9*side)
        box(x,side*1320,648,5,6,823,'Gold')
    for z in [20,398,880,1020]:
        box(0,side*1312,z,3160,17,6,'Rose' if z==398 else 'Gold')
    for i in range(12):
        y=side*(395+i*85)
        box(-1569,y,519,35,42,1035,'Copper')
        box(-1549,y,510,8,5,840,'Amber')
def ring(x,y,z,r,w,m,n=56):
    for i in range(n):
        a=2*pi*i/n
        box(x+r*cos(a),y+r*sin(a),z,2*r*math.tan(pi/n)+1.3,w,w,m,degrees(a)+90)
def portal(x,y,face):
    box(x,y,201,41,648,408,'Copper',solid=True)
    for s in [-1,1]:
        box(x+face*31,y+s*124,174,15,238,346,'Plum',solid=True)
        box(x+face*44,y+s*27,162,12,6,94,'Gold')
        for j in [0,1]:
            box(x+face*50,y+s*(255+j*31),210,8,7,418,'Amber' if j else 'Rose')
    box(x+face*49,y,415,8,580,6,'Amber')
    text(x+face*43,y,376,'F O R E S T    /    E X I T',36,yaw=0)
    light(x+face*168,y,320,1850,682)
portal(-1550,0,1)
folder='Dance floor'
cylinder(184,0,3,618,5,'Floor')
ring(184,0,6,618,5,'Gold')
ring(184,0,6,632,3,'Pulse')
for i in range(8):
    a=i*pi/4
    for s in range(3):
        r=647+8*s
        box(184+r*cos(a),r*sin(a),5,5,61-15*s,5,'Room',degrees(a))
# Two side galleries, reachable by broad stairs from the back corners.
folder='Galleries'
for side in [-1,1]:
    y=side*1100
    box(370,y,380,2380,541,52,'Ink',solid=True)
    for z,m,h in [(359,'Rose',8),(385,'Copper',33),(407,'Amber',4)]:
        box(371,side*827,z,2385,15,h,m)
    for x in range(-805,1530,92):
        cylinder(x,side*834,461,3,111,'Gold')
    box(368,side*833,516,2375,10,9,'Gold',solid=True)
    box(368,side*833,509,2375,7,4,'Rose')
    for i in range(26):
        z=406*(i+1)/26
        x=-1470+25*i+12.5
        box(x,y,z/2,25,515,z,'Stone',solid=True)
        box(x-11,y,z+1,3,500,2,'Room')
    rod((-1470,side*840,110),(-820,side*840,516),9,'Gold')
    for j in range(7):
        xx=-1463+j*103
        cylinder(xx,side*840,69+j*63,4,136,'Gold')
    for x in [-725,70,880,1450]:
        cylinder(x,side*913,537,24,1074,'Copper',True)
        for z in [54,327,456,971]:
            cylinder(x,side*913,z,38,18,'Gold')
            cylinder(x,side*913,z+12,35,5,'Amber')
        cylinder(x,side*913,748,25,369,'Pulse')
    for x in [-544,59,666,1231]:
        box(x,side*1161,463,448,120,102,'Plum',solid=True)
        box(x,side*1235,523,455,46,208,'Plum',solid=True)
        for j in range(6):box(x+j*72-180,side*1203,582,69,36,91,'Plum')
        cylinder(x,side*1005,453,12,94,'Gold')
        cylinder(x,side*1005,504,59,9,'Iron',True)
        cylinder(x,side*1005,508,60,3,'Room')
        orb(x,side*1005,525,9,'Bulb',1.35)
        light(x,side*1010,653,660,445,(1,.18,.075))
    for x in [-475,335,1150]:
        light(x,side*948,291,1140,582,(.17,.23,1) if side<0 else (1,.038,.117))
# Bottle shelves, brass rails, black marble, warm pools of light.
folder='Velvet bar'
for side in [-1,1]:
    for layer in range(3):
        z=85+layer*79
        box(70,side*1270,z,1280,121,9,'Gold')
        box(70,side*1293,z+37,1268,24,64,'Room')
        for j in range(41):
            x=-530+j*30
            if j%8==3:continue
            h=rng.uniform(23,43)
            m=rng.choice(['Copper','Glass','Plum','Iron'])
            cylinder(x,side*1240,z+5+h/2,8,h,m)
            cylinder(x,side*1240,z+12+h,4,18,m)
            cylinder(x,side*1240,z+h*.52,8.3,12,'Cream')
    box(70,side*1027,61,1250,78,122,'Copper',solid=True)
    box(70,side*1027,124,1265,94,12,'Ink',solid=True)
    box(70,side*986,106,1245,9,6,'Amber')
    for j in range(8):
        x=-482+j*156
        cylinder(x,side*893,42,9,83,'Gold')
        cylinder(x,side*893,5,30,9,'Iron')
        cylinder(x,side*893,86,33,17,'Plum',True)
        cylinder(x,side*893,76,34,4,'Gold')
        cylinder(x,side*1030,298,2,109,'Gold')
        orb(x,side*1030,236,14,'Bulb',1.37)
        light(x,side*1010,214,330,273)
log('balconies')
exec(open(here+'/stage.py',encoding='utf-8-sig').read())
log('saving interior')
assert les.save_current_level()
