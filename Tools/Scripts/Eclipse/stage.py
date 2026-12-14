folder='Orrery'
# The LED wall has its own rotating solar corona. Face -X and put UV V along -Z.
mesh('Plane',(1500,0,566),(20.5,10,1),material='Video',rot=(90,0,90))
for side in [-1,1]:
    for i in range(8):
        y=side*(753+i*65)
        h=970-i*61
        box(1430,y,537,74,44,h,'Iron')
        box(1388,y,537,7,8,h-28,'Pulse' if i%2 else 'Amber')
    for y in [656,799]:
        y*=side
        for i in range(3):
            z=126+192*i
            box(1150,y,z,148,143,189,'Dark',solid=True)
            mesh('Cylinder',(1071,y,z),(1.13,1.13,.1),material='Gold',rot=(0,-90,0))
            mesh('Cylinder',(1065,y,z),(1.058,1.058,.1),material='Iron',rot=(0,-90,0))
            orb(1058,y,z,25,'Dark')
    for i in range(5):
        x=-940+i*511
        a=(x,side*734,932)
        b=(x,side*1245,607)
        c=(x,side*1245,1033)
        for m,d in [('Copper',0),('Amber',-9)]:
            rod((a[0],a[1]+d*side,a[2]),b,15 if d==0 else 5,m)
            rod(a,c,12 if d==0 else 4,m)
        orb(*a,16,'Bulb')
# DJ decks, illuminated podium and stepped apron
for i in range(6):
    box(1202+i*28,0,16+i*32,590-i*56,1160,32,'Iron',solid=True)
    box(906+i*56,0,28+i*32,7,1162,6,'Amber' if i in [0,5] else 'Ruby')
box(1311,0,239,271,725,94,'Dark',solid=True)
box(1100,0,255,112,752,130,'Glass',solid=True)
box(1100,0,322,126,790,10,'Gold')
for i in range(44):
    box(1039,-368+i*17,253,10,10,54+42*abs(sin(i*3.08)),'Pulse')
box(1023,0,260,12,481,115,'Dark')
text(1013,0,260,'E C L I P S E',64,yaw=180)
for y in [-165,165]:
    cylinder(1100,y,330,48,6,'Dark')
    cylinder(1100,y,334,19,3,'Rose')
for r,z,m,w in [(244,880,'Amber',7),(263,895,'Gold',13),(387,935,'Pulse',7),(400,944,'Gold',14),(586,859,'Rose',4),(602,877,'Copper',16),(739,991,'Pulse',5)]:
    ring(184,0,z,r,w,m,60)
for i in range(60):
    a=pi*i/30
    h=83+96*(.5+.5*sin(6*a))
    x,y=184+493*cos(a),493*sin(a)
    cylinder(x,y,1034-h/2,2.3,h,'Room')
    orb(x,y,1034-h,5.5,'Bulb',1.55)
for i in range(140):
    x,y=rng.uniform(-1420,1460),rng.uniform(-1260,1260)
    orb(x,y,1070,rng.uniform(1,4),'Star')
for x,y,z,w,r,c in [(-465,-116,441,3680,1250,(1,.73,.58)),(210,-513,405,1950,861,(.29,.36,1)),(370,477,358,2240,894,(1,.072,.24)),(906,0,493,900,910,(1,.42,.13)),(487,0,193,940,631,(.21,.37,1)),(1383,4,471,1550,664,(1,.04,.13)),(-1196,0,461,1576,966,(.39,.18,1))]:
    light(x,y,z,w*.33,r,c)
for side in [-1,1]:
    for x in [-1120,-150,860]:
        light(x,side*663,633,1420,975,(.075,.18,1) if side==-1 else (1,.025,.129))
# The columns used by the moving stage lights are animated by UEclipseClubSubsystem.
for i in range(10):
    x=915 if i<6 else (-433 if i<8 else 358)
    y=(i-2.5)*263 if i<6 else (-1 if i%2 else 1)*709
    cylinder(x,y,843,36,65,'Dark')
    cylinder(x,y,808,29,5,'Rose' if i%2 else 'Ice')
    beam=mesh('Plane',(x,y,420),(2.6,9.1,1),material='PinkBeam' if i%2 else 'Beam',rot=(90,0,90))
    beam.set_mobility(u.ComponentMobility.MOVABLE)
    prop(beam.get_owner(),tags=[tag,'ClubBeam',str(i)])


