def stage(file):
    path=here+'/'+file+'.py'
    exec(compile(open(path,encoding='utf-8-sig').read(),path,'exec'),globals())
stage('streets')

def festoon(a,b,drop,n):
    last=a
    for i in range(1,n+1):
        t=i/n
        x,y,z=[k+(l-k)*t for k,l in zip(a,b)]
        z-=4*drop*t*(1-t)
        rod(last,(x,y,z),2.3,'Iron')
        last=x,y,z
        if i<n:
            cylinder(x,y,z-5,2.6,10,'Brass')
            orb(x,y,z-14,5.6,'Bulb',1.23)

def post(x,y,z=0,beacon=False):
    cylinder(x,y,z-110,21,474,'Timber')
    cylinder(x,y,z+79,22,18,'Iron')
    cylinder(x,y,z+119,22,12,'Brass')
    if beacon:
        cylinder(x,y,z+141,13,33,'Amber')
        cylinder(x,y,z+161,18,9,'Brass')
        orb(x,y,z+168,6,'Brass')

folder='Landings'
for x,w in gaps:
    main=x==-6450
    n=9 if main else (5 if x==150 else 6)
    length=500*n
    box(x,-470-length/2,-36,w*2,length,70,'Timber',solid=True)
    wall(x,-470-length,w*2,16)
    for i in range(n):
        y=-470-i*500
        for j in range(2 if main else 1):
            box(x+(j-.5)*w if main else x,y-250,-3,w-3 if main else 2*w-3,498,8,'Timber')
        for side in [-1,1]:
            xx=x+w*side
            box(xx,y-250,-28,22,501,72,'Timber')
            box(xx,y-250,8,9,501,4,'Brass')
            if main:
                for h,m in [(56,'Iron'),(108,'Brass')]:box(xx,y-250,h,6,500,7,m)
    for side in [-1,1]:
        xx=x+w*side
        wall(xx,-470-length/2,15,length)
        for i in range(n+1):
            y=-470-i*500
            post(xx,y,0,not i%2)
            if main and not i%2:
                light(xx,y,151,540,394)
    if main:
        for i in [1,4,7,9]:
            y=-470-i*500
            for side in [-1,1]:
                xx=x+w*side
                cylinder(xx,y,230,9,460,'Iron')
                cylinder(xx,y,421,13,22,'Brass')
                orb(xx,y,466,13,'Amber')
            festoon((x-w,y,437),(x+w,y,437),95,12)
            if i!=9:
                for side in [-1,1]:
                    xx=x+w*side
                    festoon((xx,y,414),(xx,y-500*(2 if i==7 else 3),414),95,15)
        for j in range(2):
            xx=x+(-1 if not j else 1)*234
            box(xx,-4930,55,300,18,103,'Velvet')
        for xx in [x-180,x+180]:
            mesh('SM_bench_wood_a',(xx,-4760,0),.84,0,solid=True)
    for side in [-1,1]:
        for i in range(2 if not main or side==-1 else 1):
            bx=x+side*(w+304+rng.uniform(0,38))
            by=-1370-i*1400
            if main and side==1:by=-1190
            boat=mesh('SM_SailBoat_0'+str(rng.choice([2,3,4,5]))+'a',(bx,by,-262),.89,rng.choice([0,180])+rng.uniform(-6,6))
            rod((x+side*w,by+218,67),(bx,by+366,-60),4,'Ivory')
log('marina')
stage('landmarks')
stage('exchange')
stage('walk')
