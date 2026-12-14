# Recompose the northern elevations of the Downtown West demo as working quay blocks.
folder='Merchant district'
for path,pos,rot,scale,mid,ext,over,group in street:
    x,y,z=mid
    if not (-22400<x<10850 and 260<y<5680 and z<2500):continue
    if not path.startswith('/Game/Downtown_West/Assets/'):continue
    group=path.split('/')[4]
    if group in ['ground','ground_walkways','background_mountain','playground']:continue
    name=path.split('/')[-1]
    if 'streetlight' in name or 'lightpost_' in name or 'sewer_cap' in name:continue
    if group=='foliage' and ('tree' in name and y<710):continue
    if abs(x)<520 and y<3920:continue
    c=mesh(path,pos,scale,rot=rot,solid=group!='foliage' and ext[2]>33)
    for j,s in enumerate(over):
        if s:c.set_material(j,load(s))
    if name in bounds:
        for j,orig in enumerate(bounds[name][3]):
            if not orig:continue
            if 'Glass_Building' in orig or 'Door_Glass' in orig:
                if rng.random() < (.56 if z>440 else .78):c.set_material(j,mat('Room'))
            if orig=='MI_Light_Off':c.set_material(j,mat('Amber'))
log('buildings')
# Stone quay with a brass edge and a wide walk. One flat surface for predictable movement.
folder='Promenade'
box(-5750,3000,-164,34300,7000,326,'Stone',solid=True)
for i in range(-38,19):
    x=i*600+150
    for y in range(-250,2251,500):
        mesh('SM_ground_mod_tile_a',(x,y,-17.57))
    for y in [2749,4249,5749]:
        mesh('SM_ground_mod_tile_a',(x,y,-17.57),(1,3,1))
    box(x,-494,-68,598,53,132,'Slate')
    box(x,-491,1,597,72,10,'Ivory')
    box(x,-515,-36,590,15,6,'Brass')
    if i%2==0:
        box(x,-521,-72,55,66,157,'Stone')
        box(x,-555,-67,13,5,88,'Amber')
for y in [-365,-342,295]:
    box(-5750,y,1.4,34000,5,2,'Brass')
for i in range(-18,10):
    x=i*1200-450
    if abs(x+6450)<720:continue
    mesh('SM_lightpost_light_post_a',(x,-286,1),.83,0,solid=True).set_material(1,mat('Amber'))
    light(x,-243,386,1400,745)
    if i%2==0:mesh('SM_bench_wood_a',(x+254,-214,1),.9,180,solid=True)
    mesh('SM_pot_a',(x-136,-277,1),.92,solid=True)
    mesh('SM_Res_Hou_Shrub_AlexandraPalm_Set_01_A',(x-136,-277,75),1.41,76*i)
    for j in range(4):
        mesh('SM_flowers_flower_a',(x-136+26*cos(j*1.57),-277+24*sin(j*1.57),91),1.1,j*74)
for i in range(-37,19):
    x=600*i+150
    if min(abs(x-k) for k in [-18450,-12050,-6450,150,7350])<540:continue
    mesh('SM_prop_park_railing_rail_a',(x,-464,2),(1,1.15,1),90)
    mesh('SM_prop_park_railing_pillar_a',(x-300,-464,2),.78)
def wall(x,y,w,d,h=270):
    c=box(x,y,h/2,w,d,h,'Iron',solid=True)
    c.get_owner().set_actor_hidden_in_game(True)
    c.set_cast_shadow(False)

# Open up the edge at the piers by splitting the guard into spans.

gaps=[(-18450,210),(-12050,210),(-6450,380),(150,210),(7350,210)]

prev=-22850
for x,w in gaps+[(11330,0)]:
    wall((prev+x-w)/2,-483,x-w-prev,22)
    prev=x+w
wall(-22850,3000,30,7000)
wall(11330,3000,30,7000)
wall(-5760,6210,34200,28)
for x in [-22000,-18500,-14000,-10800,-8200,-5150,-2850,-1000,1250,3430,6150,8710,10550]:
    mesh('SM_tree_narrowleaf_b',(x,5850,0),rng.uniform(1.38,2.45),x/10)
for x in [-21700,-17500,-15700,-10100,-7400,-5150,-3150,2080,5020,7890,9900]:
    light(x,830,333,2100,889,(1,.42,.137))
log('promenade')
