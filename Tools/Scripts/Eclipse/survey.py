import unreal as u, math,json,os
from math import sin,cos,pi,degrees,atan2
here=os.path.dirname(__file__)
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level('/Game/Maps/L_Forest')
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
ignored=[a for a in actors if not isinstance(a,u.LandscapeProxy)]
def ground(x,y):
    h=u.SystemLibrary.line_trace_single(world,u.Vector(x,y,18100),u.Vector(x,y,-18000),u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignored,u.DrawDebugTrace.NONE,True)
    return round(h.to_tuple()[4].z) if h else -99999
roads=[]
for a in actors:
    if 'Road' in a.get_name():
        for s in a.get_components_by_class(u.SplineComponent):
            if s.get_spline_length()>99500:
                p=s.get_location_at_distance_along_spline(86000,u.SplineCoordinateSpace.WORLD)
                roads.append((math.hypot(p.x+207,p.y-33339),s))
err,s=min(roads,key=lambda x:x[0])
u.log('CLUB: road err '+str(err))
assert err<300
sites=[]
def road(k):
    p=s.get_location_at_distance_along_spline(k*100,u.SplineCoordinateSpace.WORLD)
    d=s.get_direction_at_distance_along_spline(k*100,u.SplineCoordinateSpace.WORLD)
    return round(p.x),round(p.y),ground(p.x,p.y),round(degrees(atan2(d.y,d.x)),2)
route={k:road(k) for k in range(860,1141,5)}
for k in range(915,987,5):
    x,y,g,r=route[k]
    for side in (-90,90):
        a=math.radians(r+side)
        def z(u,v):return ground(x+u*cos(a)-v*sin(a),y+u*sin(a)+v*cos(a))
        zs=[z(i,j) for i in range(1000,4100,500) for j in range(-1500,1501,500)]
        za=[z(i,0) for i in range(0,1501,150)]
        score=max(zs)-min(zs)+abs(max(zs)-g)+max(0,max(za)-g)*2
        sites.append([score,k,x,y,g,r+side,min(zs),max(zs),za])
json.dump([route,sorted(sites)],open(here+'/survey.json','w'))
u.log('CLUB: best '+str(sorted(sites)[:2]))
