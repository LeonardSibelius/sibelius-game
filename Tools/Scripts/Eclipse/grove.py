import os
target='L_EclipseGrove'
exec(open(os.path.join(os.path.dirname(__file__),'venue.py'),encoding='utf-8-sig').read())
folder='Approach'
box(1460,0,-218,420,1470,436,'Stone',solid=True)
def ramp(y,w,z,h,m,walk=False):
    mesh('Cube',(745,y,-70+z-h/2),(10.197,w/100,h/100),material=m,rot=(0,7.89,0),solid=walk)
ramp(0,1030,0,32,'Stone',True)
ramp(0,388,1,2,'Plum')
box(1455,0,1,410,388,2,'Plum')
for sign in (-1,1):
    for y in (191,475):
        ramp(sign*y,5,2,3,'Amber')
        box(1455,sign*y,2,410,5,3,'Amber')
    for i in range(6):
        x=335+180*i
        y=sign*472
        z=-126+25*i
        cylinder(x,y,z+45,11,98,'Gold')
        cylinder(x,y,z+78,12,21,'Room')
        orb(x,y,z+91,14)
        if i==2:light(x,y,z+105,630,345)
        if i:
            for j in range(6):
                t=j/6
                rod((x-180+180*t,y,z+52+25*t-24*sin(t*pi)),(x-150+180*t,y,z+56+25*t-24*sin((t+1/6)*pi)),6,'Plum')
    for i in range(4):
        x=600+i*248
        y=sign*701
        z=-55+i*16
        cylinder(x,y,z-250,73,500,'Copper')
        cylinder(x,y,z,76,6,'Gold')
        cylinder(x,y,z+18,38,34,'Iron')
        orb(x,y,z+55,38,'Room',.95)
folder='Palace'
box(3010,0,200,2440,2790,1620,'Dark',solid=True)
box(1860,0,148,512,1060,1400,'Iron',solid=True)
for sign in (-1,1):
    y=sign*940
    box(1730,y,100,348,896,1180,'Glass',solid=True)
    for z in (32,566,620,675):
        box(1710,y,z,400,900,22,'Gold')
        box(1700,y,z+14,405,898,5,'Amber' if z!=620 else 'Rose')
    for i in range(13):
        b=sign*(552+i*66)
        box(1540,b,304,33,10,530,'Copper')
        box(1522,b,304,4,2,509,'Room')
        box(1551,b+sign*31,330,6,45,408,'Ruby' if i%4==0 else 'Dark')
    for j in range(3):
        y=sign*(502-j*57)
        h=833+81*j
        box(1620,y,h/2-110,276,47,h+220,'Copper')
        box(1477,y,h/2,9,9,h-15,'Room')
        box(1480,y,h,22,50,9,'Gold')
    for j in range(8):
        x=1960+302*j
        box(x,sign*1396,340,236,14,521,'Glass')
        for a in (-116,115):box(x+a,sign*1410,325,6,6,650,'Room')
    light(1310,sign*940,324,2950,790,(.85,.042,.13))
    for j in range(3):
        y=sign*(298+j*46)
        cylinder(1530,y,192,21,390,'Gold')
        cylinder(1530,y,186,22,219,'Room')
    for y in (sign*118,):
        box(1597,y,160,10,228,320,'Glass')
        for j in (-106,106):box(1584,y+j,160,15,9,320,'Gold')
        for z in (19,272,311):box(1584,y,z,15,225,13,'Gold')
        box(1568,sign*32,133,17,8,83,'Bulb')
    light(1340,sign*306,257,1320,523)
folder='Marquee'
for z,m,w in [(358,'Gold',560),(373,'Room',555),(393,'Ink',550),(413,'Amber',536),(424,'Gold',532)]:
    box(1360,0,z,w,1105,19,m)
for y in range(-480,481,60):
    for x in (1120,1260,1400):orb(x,y,345,7)
box(1310,0,526,439,840,184,'Dark')
text(1085,0,526,'E C L I P S E',119,yaw=180)
for z in (444,609):box(1088,0,z,15,832,5,'Amber')
for side in (-1,1):
    text(1360,side*557,388,'E C L I P S E',35,yaw=side*90)
for x,z,r,m in [(1530,845,235,'Gold'),(1490,845,219,'Iron'),(1474,845,189,'Amber'),(1462,845,174,'Ink')]:
    mesh('Cylinder',(x,0,z),(r/50,r/50,.19),material=m,rot=(0,-90,0))
for i in range(72):
    t=i*pi/36
    r=243+42*(i%2)
    rod((1483,230*cos(t),845+230*sin(t)),(1483,r*cos(t),845+r*sin(t)),5,'Room')
prop(light(922,0,560,650,587),specular_scale=0.)
log('forest pavilion')
assert les.save_current_level()


