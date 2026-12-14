folder='West Pier'
x,y=-6450,-550
for side in [-1,1]:
    xx=x+side*345
    for z,r,h,m in [(66,43,132,'Slate'),(264,24,283,'Copper'),(116,42,16,'Brass'),(369,35,29,'Brass'),(489,31,196,'Iron'),(565,38,24,'Brass')]:
        cylinder(xx,y,z,r,h,m,True)
    orb(xx,y,610,33,'Bulb',1.45)
    for dx in [-18,18]:
        box(xx+dx,y-17,246,4,4,212,'Amber')
    light(xx,y-66,350,1850,614)
box(x,y,465,702,53,149,'Slate')
for z in [394,536]:
    box(x,y-28,z,719,9,8,'Brass')
    box(x,y-29,z+(14 if z==394 else -14),634,8,3,'Amber')
text(x,y-31,464,'S I B E L I U S',79)
for k in range(13):
    orb(x+46*(k-6),y-12,383,6.1,'Bulb')
# A second, smaller sign is visible from aboard the landing. Along +X is left when facing inland (+Y).
def direction(x,y,angle,copy):
    cylinder(x,y,148,11,296,'Iron',True)
    cylinder(x,y,39,18,78,'Brass')
    orb(x,y,313,14,'Bulb')
    def point(d,s,z):return (x+d*cos(angle)-s*sin(angle),y+d*sin(angle)+s*cos(angle),z)
    box(*point(0,0,235),24,371,79,'Copper',degrees(angle))
    for z in [198,272]:box(*point(13,0,z),3,376,4,'Brass',degrees(angle))
    text(*point(14,-24,235),copy,43,yaw=degrees(angle))
    for z in [216,254]:rod(point(17,143,z),point(17,168,235),7,'Amber')
    rod(point(17,168,235),point(17,120,235),7,'Amber')
    light(*point(112,0,307),870,352)
direction(-6240,-920,-pi/2,'NIGHTCLUB')
# A trail of festoons to the nightclub entrance under the Exchange.
folder='Lantern Walk'
for k in range(6):
    x=-6450+k*1200
    for j in range(2):
        offset=j*590
        xx=x+offset
        cylinder(xx,555,238,9,476,'Iron',True)
        orb(xx,555,490,18,'Amber')
        festoon((xx,555,467),(x+1200-offset,-298,430),109,16)
    if k%2==0:
        mesh('SM_bench_wood_b',(x+240,548,1),.83,0,solid=True)
    else:
        mesh('SM_food_cart',(x+258,560,1),1,-90,solid=True)
    light(x+310,208,315,1380,630)
folder='Nightclub entrance'
x,y=76,1003
for w in [-156,156]:
    box(x+w,y-20,207,22,58,413,'Iron')
    box(x+w,y-53,205,6,6,390,'Rose')
for z,d,h,m in [(387,296,41,'Copper'),(414,313,12,'Rose'),(476,296,114,'Iron'),(543,301,11,'Brass'),(558,315,9,'Rose')]:
    box(x,y-130,z,686,d,h,m)
text(x,y-282,476,'N I G H T C L U B',69)
for k in range(16):
    orb(x+40*(k-7.5),y-262,360,7,'Bulb')
for side in [-1,1]:
    light(x+side*222,y-214,335,1850,603,(1,.049,.129))
    box(x+side*72,y-87,175,142,26,343,'Velvet')
    box(x+side*26,y-103,160,6,12,94,'Brass')
box(x,y-115,30,298,12,40,'Dark')
text(x,y-125,29,'OPENING SOON',22)
log('West Pier and lantern walk')
