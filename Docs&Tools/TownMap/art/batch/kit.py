"""Town mesh builders. Local -Y faces world +X. Keep object groups editable."""
import math
from math import sin, cos, pi, tau
import random
from collections import defaultdict
import bpy
import bmesh
from mathutils import Vector as V, Matrix
import lib as L
from components import srgb

rng = random.Random(72)
meshes = defaultdict(lambda: ([], [], []))
offset = (0, 0)
transform = Matrix.Identity(4)
from contextlib import contextmanager


@contextmanager
def local(x=0, y=0, z=0, rot=0, scale=1):
    global transform
    old = transform
    transform = old @ Matrix.Translation((x,y,z)) @ Matrix.Rotation(rot,4,"Z") @ Matrix.Scale(scale,4)
    try:
        yield
    finally:
        transform = old


def mesh(name, vs, fs, mat):
    verts, faces, mats = meshes[name]
    n = len(verts)
    verts.extend(tuple(transform @ V(v)) for v in vs)
    faces.extend(tuple(n+i for i in f) for f in fs)
    mats.extend([mat]*len(fs))


def finish(x, y, angle=pi/2):
    ink = bpy.data.collections.new("Ink")
    L.S.collection.children.link(ink)
    for name,(vs,fs,mats) in meshes.items():
        if not fs:
            continue
        ob = L.poly(vs,fs,None,name)
        ob.location = (x,y,0)
        ob.rotation_euler.z = angle
        slots = {}
        for face,m in zip(ob.data.polygons,mats):
            if m not in slots:
                slots[m] = len(slots)
                ob.data.materials.append(m)
            face.material_index = slots[m]
        bm=bmesh.new()
        bm.from_mesh(ob.data)
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        bm.to_mesh(ob.data)
        bm.free()
        if name in ('Walls','Roof','Doors','Frames','Pillars','Eaves','Beams','Fittings','Props','Lintels','Arcade','Stairs','Towers'):
            ink.objects.link(ob)
    bpy.context.view_layer.update()
    return ink


def color(code):
    return L.mat_basic("VC"+code,srgb(code))


def texture(code, alt, kind="plaster", scale=.48):
    return L.mat_textured("VC"+code+alt,kind,srgb(code),srgb(alt),scale=scale,bump=.16)


def colors(seq):
    return [color(h) for h in seq.split()]


cream=texture('FFE3B5','CF986D')
pink=texture('FBD5A6','CE7970')
pale=texture('FFF2CB','CCA584')
stone=texture('CBAF99','897469','stone',.46)
ash=texture('918278','655049','stone',.53)
oak=texture('A46038','62361F','wood',.8)
beam=texture('6E3925','351F1C','wood',1.25)
wear=texture('BE9167','764833')
blue=texture('B5CBCA','657578')
white=color('F9DDAE')
dark=color('392122')
iron=color('34262A')
gold=color('E5AB48')
red=color('98243E')
glass=L.mat_basic("Amber",srgb('FF8825'),emit=srgb('FFAA30'),emit_strength=1.95)
light=L.mat_basic("Lamp",srgb('FFAD28'),emit=srgb('FFB32A'),emit_strength=5)
shades=colors('BB334F F14568 F58391 FFE0BF')
leaves=colors('2B4826 64742A 3E6627 91A33B')
masonry=colors('E2C09C B98869 E4B88C F4CD9E')
roofs={k:colors(v) for k,v in {
 'rose':'74182F A21E3B AA2B4B 90152E BC3C46',
 'slate':'23334F 324667 435475 213355 394163',
 'rust':'863F29 AB5732 C4683A A63726 9A392B',
 'worn':'593A31 834D36 734634 984E36 56342A',
 'harbour':'244461 3E606B 415873 2E3852 516672',
 'green':'17504E 23655B 277061 155450',
 'violet':'44335B 534770 302744 604F75',
 'azure':'203F78 275089 203667 2C4983',
 'wine':'6A182E 791937 9A2044 691338'
}.items()}


def prism(name, base, delta, m):
    n=len(base)
    vs=list(base)+[tuple(V(p)+V(delta)) for p in base]
    faces=[tuple(range(n)),tuple(range(n,2*n))]
    faces.extend((i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n))
    mesh(name,vs,faces,m)


def box(x,y,z,w,d,h,m,name='Frames'):
    a,b=w/2,d/2
    prism(name,[(x-a,y-b,z),(x+a,y-b,z),(x+a,y+b,z),(x-a,y+b,z)],(0,0,h),m)


def rod(a,b,t,m,name='Beams',n=4,r2=None):
    a,b=V(a),V(b)
    if (b-a).length<.0001:
        return
    q=V((0,0,1)).rotation_difference((b-a).normalized())
    radii=(t/2,t/2 if r2 is None else r2)
    vs=[v+q@V((r*cos(tau*i/n),r*sin(tau*i/n),0)) for v,r in zip((a,b),radii) for i in range(n)]
    mesh(name,vs,[tuple(range(n)),tuple(range(n,2*n))]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],m)


def cyl(x,y,z,r,h,m,r2=None,n=12,name="Fittings"):
    rod((x,y,z),(x,y,z+h),r*2,m,name,n,r2)


def ball(x,y,z,r,m,sy=1,sz=1,name="Leaves",n=7):
    vs=[(x+r*cos(a)*sin(b),y+r*sy*sin(a)*sin(b),z+r*sz*cos(b)) for b in (pi/4,pi/2,3*pi/4) for a in [tau*i/n for i in range(n)]]
    vs.extend([(x,y,z+r*sz),(x,y,z-r*sz)])
    fs=[(j+i,j+(i+1)%n,j+(i+1)%n+n,j+i+n) for j in (0,n) for i in range(n)]
    fs.extend((3*n,i,(i+1)%n) for i in range(n))
    fs.extend((3*n+1,2*n+i,2*n+(i+1)%n) for i in range(n))
    mesh(name,vs,fs,m)


def bloom(x,y,z,r=.2,palette=shades):
    ball(x,y,z,r,rng.choice(leaves))
    for k in range(3):
        a=k*tau/3+rng.random()
        ball(x+.68*r*cos(a),y+.68*r*sin(a),z+.68*r,r*.50,rng.choice(palette),sz=.8,name="Blossoms",n=5)


def planter(x,y,z=0,w=.7,palette=shades):
    cyl(x,y,z,w*.34,w*.68,stone,w*.49)
    cyl(x,y,z+w*.58,w*.54,w*.14,pale)
    for k in range(5):
        bloom(x+cos(k*1.257)*w*.28,y+sin(k*1.257)*w*.28,z+w*rng.uniform(.8,1.08),w*.29,palette)


def trail(x,y,z,h,palette=shades):
    for i in range(int(h*5)):
        bloom(x+sin(i*.67)*.12+rng.uniform(-.11,.11),y,z+i*.20,rng.uniform(.14,.26),palette)


def arch(x,y,z,w,h,m=pale,t=.14,fill=dark,legs=True):
    r=w/2
    s=z+h-r
    if fill:
        outline=[(x-r,y,z),(x+r,y,z)]+[(x+r*cos(i*pi/16),y,s+r*sin(i*pi/16)) for i in range(17)]
        prism("Doors",outline,(0,-.055,0),fill)
    if legs:
        for sign in (-1,1):
            box(x+sign*(r+t/2),y-.066,z,t,.18,h-r,m,"Pillars")
    for i in range(11):
        a,b=i*pi/11+.006,(i+1)*pi/11-.006
        R=r+t*(1.3 if i==5 else 1)
        prism("Lintels",[(x+rad*cos(ang),y-.155,s+rad*sin(ang)) for rad,ang in [(r,a),(r,b),(R,b),(R,a)]],(0,.17,0),m if i%2 else white if m==pale else m)


def door(x,y,z=.15,w=1.2,h=2.28,arched=True,m=pale):
    if arched:
        arch(x,y-.01,z,w,h,m,fill=oak)
    else:
        box(x,y-.06,z,w+.22,.15,h+.12,beam,"Doors")
        box(x,y-.15,z,w,.06,h,oak,"Doors")
    fy=y-(.085 if arched else .20)
    s=h-(w/2 if arched else .06)
    for k in (-1,1):
        for v,H in ((.1,s*.30),(s*.42,s*.53)):
            box(x+k*w*.24,fy,z+v,w*.4,.057,H,beam,"Doors")
            box(x+k*w*.24,fy-.034,z+v+.055,w*.31,.03,H-.11,oak,"Doors")
        ball(x+k*.095,fy-.08,z+.87,.056,gold,name='Brass')
    box(x,fy-.04,z,.044,.055,s,dark)
    if arched:
        box(x,fy-.04,z+s,w,.08,.065,beam)
        for k in (-1,0,1):
            rod((x,fy-.04,z+s),(x+k*w*.34,fy-.04,z+s+w*(.34 if k else .5)),.058,beam)
    box(x,y-.19,z-.13,w+.40,.52,.14,m,"Stairs")


def lamp(x,y,z,strength=22):
    box(x,y-.11,z+.28,.08,.34,.075,iron)
    y-=.27
    cyl(x,y,z-.19,.135,.38,light,.17,6,'Glow')
    for h in (-.22,.19):
        cyl(x,y,z+h,.19,.05,iron,n=6)
    cyl(x,y,z+.23,.21,.17,beam,.045,6)
    ball(x,y,z+.42,.052,gold)
    for i in range(4):
        a=pi*.5*i+.73
        rod((x+.145*cos(a),y+.145*sin(a),z-.19),(x+.174*cos(a),y+.174*sin(a),z+.19),.032,iron)
    if strength:
        L.point_light(*(Matrix.Rotation(pi/2,4,'Z') @ (transform @ V((x,y-.19,z))) + V((*offset,0))),strength,(1,.42,.09),.38)


def window(x,y,z,w=.92,h=1.25,trim=beam,flowers=False,rounded=False,shutters=False,lit=True,pane=None):
    glazing=(pane or glass) if lit else dark
    if rounded:
        arch(x,y-.015,z,w,h,trim,.093,glazing)
    else:
        box(x,y-.05,z-.07,w+.17,.115,h+.14,trim)
        box(x,y-.124,z,w,.04,h,glazing,"Glass")
    box(x,y-.165,z,.05,.052,h,beam,"Sash")
    box(x,y-.164,z+.59*h,w,.052,.054,beam,"Sash")
    box(x,y-.12,z-.115,w+.28,.29,.12,trim)
    if shutters:
        for side in (-1,1):
            u=x+side*(w*.5+.235)
            box(u,y-.10,z,.26,.12,h,oak)
            for v in (.18,h-.22):
                box(u,y-.18,z+v,.26,.05,.055,beam)
    if flowers:
        box(x,y-.21,z-.32,w+.26,.4,.23,oak,"Props")
        for i in range(6):
            bloom(x+w*(i/5-.5),y-.33,z-.03+rng.uniform(-.075,.075),.165)


def roof(x,y,z,w,d,rise,key='rose',hip=.68,axis=False,tiles=True):
    if axis:
        with local(x,y,z,pi/2):
            roof(0,0,0,d,w,rise,key,hip,False,tiles)
        return
    W,D=w*.5,d*.5
    R=max(.045,W-min(W,D)*hip)
    corners=[V((x+a*W,y+b*D,z)) for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    peaks=[V((x+a*R,y,z+rise)) for a in [-1,1,1,-1]]
    pal=roofs[key]
    for j in range(4):
        k=(j+1)%4
        a,b,c,e=corners[j],corners[k],peaks[k],peaks[j]
        if hip==0 and j%2:
            continue
        prism('Roof',[a,b,c,e] if (e-c).length>.01 else [a,b,c],(0,0,-.11),pal[0])
        rod(a,b,.19,beam,'Eaves')
        rod(a,e,.16,pal[1],'Eaves',8)
        if not tiles: continue
        N=max(2,round(((a+b-c-e)*.5).length/.32))
        for i in range(N):
            p,q=i/N,(i+1)/N
            l,r=a.lerp(e,p),b.lerp(c,p)
            u,v=a.lerp(e,q),b.lerp(c,q)
            n=max(1,round((r-l).length/.42))
            for t in range(n):
                f,g=t/n,(t+1)/n
                if i%2:
                    f=max(0,f-.43/n)
                    if g<1:g-=.43/n
                H=rng.uniform(.035,.059)
                low,high=V((0,0,H)),V((0,0,.008))
                pts=[l.lerp(r,f)+low,l.lerp(r,g)+low,u.lerp(v,g)+high,u.lerp(v,f)+high]
                if (u-v).length<.01:pts.pop()
                prism('Tiles',pts,(0,0,-.038),rng.choice(pal))
    rod(peaks[0],peaks[1],.17,pal[2],'Eaves',8)


def gable(x,y,z,w,h,d,m):
    prism("Walls",[(x-w/2,y,z),(x+w/2,y,z),(x,y,z+h)],(0,d,0),m)
    for s in (-1,1):
        rod((x+s*w/2,y-.04,z),(x,y-.04,z+h),.14,beam)


def dormer(x,y,z,key,m=cream,s=1):
    with local(x,y,z,scale=s):
        box(0,.45,0,1.12,1,.91,m,"Walls")
        gable(0,-.051,.91,1.13,.53,1.03,m)
        roof(0,.45,.95,1.42,1.42,.65,key,0,True,False)
        window(0,-.058,.14,.56,.63)


def chimney(x,y,z,h=1.4,m=stone):
    box(x,y,z,.49,.56,h,m,"Walls")
    box(x,y,z+h-.19,.64,.69,.19,pale,"Eaves")
    box(x,y,z+h,.36,.43,.015,iron)


def bench(x,y,z=0,w=1.65):
    for side in (-1,1):
        box(x+side*w*.39,y,z,.1,.43,.48,beam,'Props')
        box(x+side*w*.39,y+.17,z,.09,.10,.98,beam,'Props')
    box(x,y,z+.45,w,.51,.095,oak,'Props')
    for k in (0,1):
        box(x,y+.18,z+.63+k*.18,w,.09,.14,oak,'Props')


def column(x,y,z,h,m=pale,r=.15):
    cyl(x,y,z,r,h,m,r*.85,10,'Pillars')
    for v in (0,h-.19):
        box(x,y,z+v,r*3.1,r*3.1,.19,m,'Pillars')
        cyl(x,y,z+v+(.19 if v==0 else -.10),r*1.35,.10,m)


def arcade(y,z,w,h,n,m=pale):
    step=w/n
    gap=step-.29
    for i in range(n+1):
        column(-w/2+i*step,y,z,h-gap/2,m)
    for i in range(n):
        x=-w/2+(i+.5)*step
        arch(x,y+.10,z,gap,h,m,.15,None,False)
        for k in range(12):
            dx=gap*((k+.5)/12-.5)
            v=(gap/2)**2-dx**2
            bottom=h-gap/2+math.sqrt(max(0,v))+.06
            box(x+dx,y+.035,z+bottom,gap/12+.006,.16,h+.31-bottom,m,'Spandrel')
    box(0,y,z+h+.11,w+.46,.42,.25,m,'Eaves')


def railing(x,y,z,w,m=beam,h=.86,lux=False):
    for v in (0,h-.10):
        box(x,y,z+v,w,.14,.12,m,"Frames")
    n=round(w/.26)
    for i in range(n+1):
        u=x+w*(i/n-.5)
        cyl(u,y,z,.054,h,m,n=6,name='Rails')
        if lux:
            cyl(u,y,z+.13,.066,h*.45,m,.103,8,'Rails')
            ball(u,y,z+h*.60,.103,m,name='Rails')


def cypress(x,y,h=4,r=.46):
    cyl(x,y,0,.10,h*.78,oak)
    for j in range(5):
        ball(x+.025*sin(j),y,h*(.27+.14*j),r*(1-.12*j),leaves[j%3],sz=h*.28/r)


def cargo(x,y,z=0,s=1,barrel=False):
    if barrel:
        cyl(x,y,z,.35*s,.48*s,oak,.41*s)
        cyl(x,y,z+.48*s,.41*s,.48*s,oak,.35*s)
        for t in (.15,.46,.81):
            cyl(x,y,z+t*s,(.43 if t==.46 else .395)*s,.065*s,iron)
    else:
        box(x,y,z,s,s,s,oak,'Props')
        for side in (-1,1):
            box(x+side*.435*s,y,z,.115*s,s+.05,s,beam,'Props')
            rod((x-.45*s,y+side*.52*s,z+.07*s),(x+.45*s,y+side*.52*s,z+.93*s),.12*s,beam,'Props')
            rod((x+side*.52*s,y-.45*s,z+.07*s),(x+side*.52*s,y+.45*s,z+.93*s),.12*s,beam,'Props')


def pediment(x,y,z,w,m=pale):
    with local(x,y,z):
        gable(0,0,0,w,w*.32,.24,m)
        box(0,-.045,-.11,w+.19,.37,.14,m,'Lintels')
        for s in (-1,1):
            rod((w*.55*s,-.12,-.01),(0,-.12,w*.34),.16,m,'Lintels')
        ball(0,-.105,w*.118,w*.065,gold,.4,1,'Brass')


def awning(x,y,z,w,d,m,alt=None,drop=.48):
    n=max(3,round(w/.33))
    for k in range(n):
        l=x-w/2+w*k/n
        r=l+w/n+.003
        cloth=m if not alt or k%2==0 else alt
        prism('Canvas',[(l,y,z),(r,y,z),(r,y-d,z-drop),(l,y-d,z-drop)],(0,0,-.05),cloth)
        box((l+r)/2,y-d,z-drop-.17,r-l,.08,.19,cloth,'Canvas')
        ball((l+r)/2,y-d,z-drop-.15,(r-l)*.49,cloth,.25,.58,'Canvas')
    for s in (-1,1):
        u=x+s*(w/2-.06)
        rod((u,y,z-drop-.65),(u,y-d,z-drop),.072,beam)


def balcony(x,y,z,w,m=beam,depth=.83):
    box(x,y-depth/2,z-.18,w+.22,depth+.19,.19,m,'Eaves')
    railing(x,y-depth,z,w,m,.86,m==pale)
    for s in (-1,1):
        u=x+s*w/2
        with local(u,y-depth/2,z,pi/2):railing(0,0,0,depth,m)
        rod((u,y,z-.77),(u,y-depth,z-.16),.14,m)


def bay(x,y,z,h,key,m,compact=False,pane=None):
    cyl(x,y,z,1.37,h,m,n=8,name='Walls')
    for v in (0,h-.23):
        cyl(x,y,z+v,1.47,.22,pale,n=8,name='Eaves')
    for t in range(-2,2):
        with local(x,y,z,(t+.5)*pi/4):
            if compact:
                if t in (-1,0):
                    window(0,-1.27,1.03,.66,1.20 if pane else 1.45,beam,False,True,pane=pane)
                box(0,-1.28,.77,1.07,.15,.13,pale,'Lintels')
                box(0,-1.28,2.69,1.07,.15,.13,pale,'Lintels')
            else:
                window(0,-1.27,.45,.75,h-.95,beam,False,True)
    cyl(x,y,z+h,1.61,1.55,roofs[key][0],.18,8,'Roof')
    ball(x,y,z+h+1.57,.14,gold)


def goods(x,y,w,bread=False):
    box(x,y,0,w,.79,.78,oak,'Props')
    for j in (-1,1):
        box(x,y+j*.4,.66,w+.12,.09,.19,beam,'Props')
    for i in range(4):box(x+w*(i/3-.5),y-.44,.04,.09,.07,.82,beam,'Props')
    for i in range(int(w*3)):
        for j in range(3):
            ball(x-w/2+.18+i*.33,y-.27+j*.27,.91+rng.random()*.09,.16,gold if bread else [gold,red,leaves[3]][i%3],1,1.47 if bread else 1,'Fruit')
