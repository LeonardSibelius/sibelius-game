# East Exchange. Sea-green cupola and four working-height clock faces above the promenade.
folder='East Exchange'
cx,cy=76,1520
for h,d,z,m in [(130,1120,65,'Stone'),(35,1080,145,'Brass'),(555,970,440,'Slate'),(44,1110,740,'Ivory'),(30,1130,774,'Brass'),(32,1115,805,'Amber'),(1150,806,1390,'Copper'),(70,889,1970,'Ivory'),(24,933,2015,'Amber'),(650,816,2350,'Slate'),(61,956,2700,'Brass'),(33,980,2745,'Room')]:
    box(cx,cy,z,d,d,h,m,solid=h>100)
for j in range(4):
    t=j*pi*.5
    def pt(d,w,h):return cx+d*cos(t)-w*sin(t),cy+d*sin(t)+w*cos(t),h
    def plate(d,w,z,length,width,height,m):
        box(*pt(d,w,z),length,width,height,m,j*90)
    for w in [-408,-225,225,408]:
        plate(496,w,447,56,76,548,'Ivory')
        plate(528,w,447,9,12,494,'Room')
    for w in [-123,0,123]:
        plate(487,w,400,15,110,450,'Glass')
        plate(501,w,621,13,114,9,'Amber')
    for w in [-330,-230,-140,0,140,230,330]:
        plate(423,w,1390,72,53,1112,'Brass' if abs(w)>300 else 'Iron')
        plate(462,w,1390,9,16,1017,'Amber' if abs(w)>300 else 'Room')
    for h in [890,1260,1500,1885]:
        plate(436,0,h,63,807,30,'Ivory')
    for d,r,m in [(419,312,'Brass'),(434,292,'Iron'),(449,275,'Room'),(460,251,'Ivory')]:
        mesh('Cylinder',pt(d,0,2350),(r/50,r/50,.17),material=m,rot=(0,90,j*90))
    for i in range(12):
        a=pi*i/6
        rod(pt(475,190*sin(a),2350+190*cos(a)),pt(475,241*sin(a),2350+241*cos(a)),19 if i%3 else 32,'Iron')
    for a,l in [(-.87,146),(.98,212)]:
        rod(pt(488,0,2350),pt(488,sin(a)*l,2350+cos(a)*l),20,'Dark')
    light(*pt(646,0,2360),2700,552,(1,.64,.32))
cylinder(cx,cy,2900,335,293,'Room')
for i in range(16):
    a=i*pi/8
    cylinder(cx+338*sin(a),cy+338*cos(a),2899,18,299,'Brass')
cylinder(cx,cy,3056,413,56,'Iron')
orb(cx,cy,3086,395,'Copper',1.27)
for i in range(12):
    a=i*pi/6
    def ridge(theta):
        return cx+397*cos(theta)*sin(a),cy+397*cos(theta)*cos(a),3086+503*sin(theta)
    for k in range(6):rod(ridge(k*pi/12),ridge((k+1)*pi/12),14,'Brass')
cylinder(cx,cy,3660,25,320,'Brass')
orb(cx,cy,3650,71,'Amber')
orb(cx,cy,3830,24,'Bulb')
log('Exchange')
