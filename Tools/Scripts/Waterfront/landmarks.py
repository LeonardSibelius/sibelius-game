folder='Horizon'
for i in range(19):
    angle=rng.uniform(-2.74,-.34)
    dist=rng.uniform(27000,51000)
    mesh('SM_RocksG_DarkRock_G1',(dist*cos(angle),dist*sin(angle),-1350),(rng.uniform(3,8),rng.uniform(3,6),rng.uniform(1.55,4.8)),i*73)
for i in range(9):
    mesh('SM_big_ElvenCompPart_Tower'+str(i%2+1),(-25100+i*4790,12700+rng.uniform(0,3200),-700),rng.uniform(1.08,1.84),i*90)
for i in range(21):
    mesh('SM_House_0'+str(i%3+1),(-24000+1870*i,9710,-90),1.77,180)
folder='East mole'
for i in range(15):
    a=i*2.39
    mesh('SM_RocksG_DarkRock_G2',(8300+1350*sin(a),-8360+760*cos(a),-386),(1.31,1.6,rng.uniform(.5,1.1)),i*84)
x,y=8300,-8360
for z,r,h,m in [(377,680,400,'Stone'),(595,572,44,'Ivory'),(706,409,204,'Slate'),(829,419,55,'Brass'),(1149,318,600,'Ivory'),(1550,318,204,'Velvet'),(1910,318,520,'Ivory'),(2230,399,128,'Iron'),(2308,415,25,'Brass'),(2470,200,320,'Bulb'),(2640,278,46,'Iron')]:cylinder(x,y,z,r,h,m)
for i in range(12):
    a=pi*i/6
    cylinder(x+215*sin(a),y+215*cos(a),2470,13,330,'Iron')
orb(x,y,2650,257,'Copper',.86)
orb(x,y,2880,40,'Brass')
light(x,y,2450,29000,2240)

