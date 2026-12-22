"""Golden Rose, Tier I — pilot v0.2. Reference EST-GR left panel.
Run with Blender --background --python-exit-code 1 --python this_file -- output_dir [samples].
No writes to live game resources.
"""
import sys, math, random, json, time
from pathlib import Path
import bpy
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "blender"))
import lib as L
args = sys.argv[sys.argv.index("--")+1:]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
samples = int(args[1]) if len(args)>1 else 16
rng = random.Random(173)
def rgb(h):
    s=[int(h[i:i+2],16)/255 for i in (0,2,4)]
    return tuple(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in s)
def mat(n,h): return L.mat_basic("GR_"+n,rgb(h))
plaster=L.mat_textured("GR_plaster","plaster",rgb("E1BA87"),rgb("AD7952"),scale=.65,bump=.24)
wood=L.mat_textured("GR_timber","wood",rgb("39231C"),rgb("74432A"),scale=1.1,bump=.25)
dark=mat("deep_brown","312020")
stone=L.mat_textured("GR_stone","stone",rgb("A79883"),rgb("74665D"),scale=.8,bump=.25)
cloth=mat("burgundy","701025")
cloth2=mat("red","9B1C38")
gold=mat("gold","D4AF37")
warm=L.mat_basic("GR_window",rgb("F88813"),emit=rgb("FFAB25"),emit_strength=2.6)
unlit=mat("unlit_window","463331")
tiles=[mat("tile_%s"%i,h) for i,h in enumerate(["651124","83132F","9C2041","591026","8E1736"])]
roofbase=mat("roof_underlay","541A2B")
B=L.box
beam=L.beam
# Plot is identical to golden_rose in town_map.py.
plot=(-3.2,-7.8,8.6,2.8)
B(plot[0],plot[1],0,plot[2],plot[3],.09,L.COBBLE,bevel=.02,name="plot")
# Modest two-storey rectangular house; no tower, dome, balcony or dormer.
x0,x1,y0,y1=-1.85,5.75,-4.95,1.35
cx,cy=(x0+x1)/2,(y0+y1)/2
B(x0,y0,.09,x1,y1,.46,stone,bevel=.04,name="stone_plinth")
B(x0,y0,.46,x1,y1,3.05,plaster,name="lower_storey")
a,b,c,d=x0-.22,x1+.22,y0-.22,y1+.22
B(a,c,3.05,b,d,5.75,plaster,name="jettied_upper_storey")
for xa,xb,ya,yb,zlo,zhi in [(x0,x1,y0,y1,.46,3.05),(a,b,c,d,3.05,5.75)]:
    for x in (xa,xb):
        for y in (ya,yb):
            B(x-.15,y-.15,zlo,x+.15,y+.15,zhi,wood,bevel=.028,name="corner_post")
    for z in (zlo+.10,zhi-.10):
        for y in (ya,yb):
            beam((xa,y,z),(xb,y,z),.29,wood)
        for x in (xa,xb):
            beam((x,ya,z),(x,yb,z),.29,wood)
    for x in (xa+(xb-xa)*.33,xa+(xb-xa)*.67):
        for y in (ya,yb):
            beam((x,y,zlo+.10),(x,y,zhi-.10),.21,wood)
    for y in (ya+(yb-ya)*.33,ya+(yb-ya)*.67):
        for x in (xa,xb):
            beam((x,y,zlo+.10),(x,y,zhi-.10),.21,wood)
# Secondary fascia and braces, with deeper facade relief.
for yy in (y0-.13,c-.13):
    beam((x0,yy,3.04),(x1,yy,3.04),.26,wood)
for xx in (x1+.14,b+.14):
    beam((xx,y0,3.04),(xx,y1,3.04),.26,wood)
for xx in (x0+.23,x1-.23):
    ss=1 if xx<cx else -1
    beam((xx,c-.13,3.24),(xx+ss*.66,c-.13,3.94),.17,wood)
    beam((xx,y0-.13,.62),(xx+ss*.62,y0-.13,1.26),.17,wood)
for yy in (c+.23,d-.23):
    ss=1 if yy<cy else -1
    beam((b+.14,yy,3.24),(b+.14,yy+ss*.72,3.94),.17,wood)
for xx in (x0+.15,x0+2.53,x0+5.06,x1-.15):
    for zz in (3.0,5.55):
        L.sphere(xx,c-.22,zz,.07,dark,sub=1,scale=(1,.45,1))
# Visible street windows; one entrance on east gable only.
for x in (x0+1.25,x1-1.25):
    L.window_y(x,y0,1.86,1.05,1.25,glass=warm,frame=wood)
    L.window_y(x,c,4.42,1.10,1.25,glass=warm if x>cx else unlit,frame=wood)
for y in (y0+1.15,y1-1.15):
    L.window_x(b,y,4.42,.95,1.25,glass=unlit if y<cy else warm,frame=wood)
L.window_x(x1,y1-1.10,1.92,.74,1.0,glass=warm,frame=wood)
for x in (x0+1.3,x1-1.3):
    L.window_y(x,d,4.42,.95,1.15,face=1,glass=unlit,frame=wood)
# South facade has timber panels only, never a second door.
for x in (cx-.64,cx+.64):
    beam((x,y0-.11,.63),(x,y0-.11,2.83),.16,wood)
beam((cx-.61,y0-.13,.80),(cx+.61,y0-.13,2.68),.15,wood)
beam((cx+.61,y0-.13,.80),(cx-.61,y0-.13,2.68),.15,wood)
def surround_y(x,y,z,w,h):
    for dx in (-w/2-.14,w/2+.14):
        B(x+dx-.09,y-.20,z-h/2-.15,x+dx+.09,y-.065,z+h/2+.15,wood,bevel=.02)
    for dz in (-h/2-.15,h/2+.15):
        B(x-w/2-.25,y-.23,z+dz-.08,x+w/2+.25,y-.05,z+dz+.08,wood,bevel=.02)
def surround_x(x,y,z,w,h):
    for dy in (-w/2-.14,w/2+.14):
        B(x+.065,y+dy-.09,z-h/2-.15,x+.20,y+dy+.09,z+h/2+.15,wood,bevel=.02)
    for dz in (-h/2-.15,h/2+.15):
        B(x+.05,y-w/2-.25,z+dz-.08,x+.23,y+w/2+.25,z+dz+.08,wood,bevel=.02)
for xx in (x0+1.25,x1-1.25):
    surround_y(xx,y0,1.86,1.05,1.25)
    surround_y(xx,c,4.42,1.10,1.25)
for yy in (y0+1.15,y1-1.15):
    surround_x(b,yy,4.42,.95,1.25)
surround_x(x1,y1-1.10,1.92,.74,1.0)
# The sole main door is east-facing, panelled and set behind red curtains.
ey=cy-.36
B(x1+.02,ey-.82,.46,x1+.12,ey+.82,2.65,dark,name="main_door")
for j in range(7):
    yy=ey-.78+(j+.5)*1.56/7
    B(x1+.12,yy-.10,.51,x1+.17,yy+.10,2.58,wood,bevel=.012,name="door_plank")
for zz in (.79,1.51,2.32):
    B(x1+.17,ey-.77,zz-.07,x1+.22,ey+.77,zz+.07,dark,bevel=.012)
L.sphere(x1+.25,ey+.19,1.42,.08,gold,sub=2)
for yy in (ey-.94,ey+.94):
    B(x1-.02,yy-.16,.08,x1+.32,yy+.16,.58,stone,bevel=.035)
for y in (ey-.85,ey+.85):
    beam((x1+.17,y,.42),(x1+.17,y,2.74),.19,wood)
beam((x1+.17,ey-.9,2.72),(x1+.17,ey+.9,2.72),.20,wood)
B(x1-.02,ey-1,.09,x1+.65,ey+1,.30,stone,bevel=.035,name="entry_step")
# Continuous mesh pleated curtains, tied at waist.
for ss in (-1,1):
    nu,nv=18,20
    verts=[]
    for j in range(nv+1):
        t=j/nv
        zz=.47+2.20*t
        outer=.83
        inner=.58*(1-(t-.33)/.67)+.025*((t-.33)/.67) if t>=.33 else .39+.19*math.sin(t/.33*math.pi/2)
        for i in range(nu+1):
            u=i/nu
            yy=ey+ss*(inner+(outer-inner)*u)
            xx=x1+.26+.07*math.sin(u*math.tau*3+.4*t)
            verts.append((xx,yy,zz))
    faces=[(j*(nu+1)+i,j*(nu+1)+i+1,(j+1)*(nu+1)+i+1,(j+1)*(nu+1)+i) for j in range(nv) for i in range(nu)]
    ob=L.poly(verts,faces,cloth,"pleated_curtain")
    ob.modifiers.new("cloth_thickness","SOLIDIFY").thickness=.016
    for p in ob.data.polygons: p.use_smooth=True
    beam((x1+.31,ey+ss*.56,1.18),(x1+.31,ey+ss*.85,1.18),.07,gold)
# Awning over south windows and east main entrance, striped red cloth.
def awning(origin,u,v,width,depth,z):
    def p(i,j,k): return (origin[0]+u[0]*i+v[0]*j,origin[1]+u[1]*i+v[1]*j,k)
    n=8
    for i in range(n):
        lo=-width/2+i*width/n; hi=lo+width/n
        m=cloth2 if i%2 else cloth
        verts=[]
        for j in range(9):
            t=j/8
            for k in range(7):
                f=k/6
                zz=z-.49*t-.14*math.sin(math.pi*t)+.035*math.cos(f*math.tau)*math.sin(math.pi*t)
                verts.append(p(lo+(hi-lo)*f,depth*t,zz))
        faces=[(j*7+k,j*7+k+1,(j+1)*7+k+1,(j+1)*7+k) for j in range(8) for k in range(6)]
        ob=L.poly(verts,faces,m,"awning")
        ob.modifiers.new("cloth_thickness","SOLIDIFY").thickness=.016
        for f in ob.data.polygons: f.use_smooth=True
        edgepts=[p(lo+(hi-lo)*k/8,depth,z-.57-.13*math.sin(math.pi*k/8)) for k in range(9)]
        toppts=[p(lo+(hi-lo)*k/8,depth,z-.49) for k in range(9)]
        L.poly(toppts+edgepts,[(k,k+1,9+k+1,9+k) for k in range(8)],m,"scalloped_valance")
        for q1,q2 in zip(edgepts,edgepts[1:]): beam(q1,q2,.025,gold)
    for i in (-width/2,width/2):
        beam(p(i,0,z),p(i,depth,z-.47),.09,wood)
        beam(p(i,0,z-1.0),p(i,depth,z-.47),.09,wood)
awning((x0+1.25,y0-.04),(1,0),(0,-1),2.48,1.10,2.97)
awning((x1+.05,ey),(0,1),(1,0),2.90,1.26,2.99)
# Gable roof ridge along X, with dark fascia and individually varied overlapping tiles.
z=5.75; rise=2.65; e=.37
for x in (a,b):
    L.gable_tri_x(x,c,d,z,rise,plaster)
    beam((x,c,z),(x,cy,z+rise),.19,wood)
    beam((x,d,z),(x,cy,z+rise),.19,wood)
    beam((x,cy,z),(x,cy,z+rise),.19,wood)
    for s in (-1,1):
        beam((x,cy+s*1.35,z),(x,cy,z+1.65),.14,wood)
half=(d-c)/2
slope=rise/half
edge=half+e
zb=z-slope*e
for s in (-1,1):
    L.poly([(a-e,cy,z+rise),(b+e,cy,z+rise),(b+e,cy+s*edge,zb),(a-e,cy+s*edge,zb)],[(0,1,2,3)],roofbase,"roof_deck")
    beam((a-e,cy+s*edge,zb),(b+e,cy+s*edge,zb),.18,wood)
    for x in (a-e,b+e):
        beam((x,cy,z+rise),(x,cy+s*edge,zb),.19,wood)
    angle=math.atan(slope)
    n=12; cols=15
    for i in range(n):
        dl=edge/n
        yy=cy+s*(i+.48)*dl
        zz=z+rise-(i+.48)*dl*slope+.055
        step=(b-a+2*e)/cols
        # Stagger joints, clip end tiles, overlap courses.
        for j in range(-1,cols+1):
            left=max(a-e,a-e+(j+(.5 if i%2 else 0))*step)
            right=min(b+e,a-e+(j+1+(.5 if i%2 else 0))*step)
            if right-left<.08: continue
            xx=(left+right)/2
            w=(right-left)*.485; h=dl/(2*math.cos(angle))*1.12
            o=B(-w,-h,-.055,w,h,.065,rng.choice(tiles),bevel=.035,name="roof_tile")
            o.location=(xx,yy,zz+rng.uniform(-.012,.025))
            o.rotation_euler=(-s*angle+s*.035,0,rng.uniform(-.012,.012))
beam((a-e,cy,z+rise+.09),(b+e,cy,z+rise+.09),.23,tiles[0])
# Stone chimney and cap.
B(x0+.75,cy-.46,6.1,x0+1.48,cy+.32,8.62,stone,bevel=.025,name="chimney")
B(x0+.65,cy-.56,8.62,x0+1.58,cy+.42,8.80,stone,bevel=.025,name="chimney_cap")
B(x0+.81,cy-.39,8.80,x0+1.42,cy+.25,8.84,dark,name="chimney_opening")
# Hanging pointed burgundy sign, gold rim and rose drawn in gold geometry.
sx=x1+1.72; sy=y1-.24; top=5.28; bottom=2.70
flag_half=.86
beam((x1,sy,top+.15),(sx+flag_half+.10,sy,top+.15),.17,wood)
beam((x1,sy,top-.55),(x1+.90,sy,top+.15),.13,wood)
L.sphere(sx+flag_half+.12,sy,top+.15,.13,gold,sub=2)
def signpt(x,z): return (x,sy-.06,z)
outline=[signpt(sx-flag_half,top),signpt(sx+flag_half,top),signpt(sx+flag_half,bottom+.43),signpt(sx,bottom),signpt(sx-flag_half,bottom+.43)]
L.poly(outline,[(0,1,2,3,4)],cloth,"rose_sign")
for p,q in zip(outline,outline[1:]+outline[:1]):
    beam((p[0],p[1]-.02,p[2]),(q[0],q[1]-.02,q[2]),.065,gold)
rz=4.12
def stroke(points,th=.05):
    def p3(p): return (sx+(p[0]-sx)*1.68,sy-.125,rz+(p[1]-rz)*1.68)
    for p,q in zip(points,points[1:]):
        beam(p3(p),p3(q),th*1.35,gold)
spiral=[]
for i in range(28):
    t=i/27*math.tau*1.65; rad=.025+.20*i/27
    spiral.append((sx+rad*math.cos(t),rz+rad*math.sin(t)))
stroke(spiral,.045)
for k in range(5):
    ang=math.tau*k/5
    stroke([(sx+(.22+.045*math.sin(math.pi*i/8))*math.cos(ang-.61+1.22*i/8),rz+(.22+.045*math.sin(math.pi*i/8))*math.sin(ang-.61+1.22*i/8)) for i in range(9)],.041)
stroke([(sx,rz-.23),(sx-.06,rz-.46),(sx-.13,rz-.53)])
stroke([(sx-.06,rz-.37),(sx+.17,rz-.31)],.055)
L.lantern(x0+.15,y0-.23,2.39,(0,-1),light=110)
L.lantern(x1+.24,ey-.98,2.39,(1,0),light=145)
L.street_lamp(-2.60,-6.76,light=125)
for x,y in [(-2.58,-5.24),(4.32,-6.55),(7.32,1.22)]:
    L.barrel(x,y,z=.09,r=.29,h=.66)
L.crate(-2.55,-4.32,s=.60,z=.09)
L.crate(7.23,-4.45,s=.55,z=.09)
# Extra grouped cargo, planters and worn masonry details near the walls.
for xx,yy in [(-2.51,-3.45),(7.22,1.72),(3.8,-6.59)]:
    L.crate(xx,yy,s=.54,z=.09)
for xx,yy in [(-2.46,-5.95),(7.33,.68)]:
    L.barrel(xx,yy,z=.09,r=.29,h=.73)
for xx,yy in [(x0+.5,y0-.48),(x1-1.1,y0-.50)]:
    L.cyl(xx,yy,.09,.43,.20,stone,verts=10,r2=.27)
    for k in range(7):
        ang=k*math.tau/7
        L.sphere(xx+.15*math.cos(ang),yy+.15*math.sin(ang),.46,.13,L.LEAF,sub=1)
        if k%2==0: L.sphere(xx+.15*math.cos(ang),yy+.15*math.sin(ang),.57,.085,cloth2,sub=2)
# Save actual model and render; shared game camera, sun and anchor.
png=out/"golden_rose_tier_01.png"
L.setup_render(str(png),samples=samples)
scene=bpy.context.scene
scene.render.image_settings.file_format="PNG"
scene.render.image_settings.color_mode="RGBA"
scene.view_settings.exposure=.55
# Thin selective anime contours; exclude ground, tiles and shadow catcher.
ink=bpy.data.collections.new("Ink architecture")
scene.collection.children.link(ink)
for ob in list(scene.objects):
    if ob.type=="MESH" and not ob.name.startswith(("roof_tile","shadowcatcher","plot")):
        ink.objects.link(ob)
scene.render.use_freestyle=True
vl=bpy.context.view_layer
fs=vl.freestyle_settings
ls=fs.linesets[0] if len(fs.linesets) else fs.linesets.new("Architecture")
ls.select_by_collection=True
ls.collection=ink
ls.select_silhouette=True
ls.select_border=True
ls.select_crease=True
ls.select_external_contour=True
ls.select_material_boundary=False
# Empty factory scene may have a line set without a linked style.
if ls.linestyle is None:
    ls.linestyle=bpy.data.linestyles.new("Golden Rose architecture ink")
ls.linestyle.color=(.10,.038,.025)
ls.linestyle.thickness=1.45
assert len([o for o in scene.objects if o.name=="main_door"])==1
assert not any(o.name.startswith("side_door") for o in scene.objects)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"golden_rose_tier_01.blend"))
t=time.monotonic()
L.render()
meta=json.loads(png.with_suffix(".json").read_text())
assert max(meta["width"],meta["height"])<=4096
img=bpy.data.images.load(str(png),check_existing=False)
assert img.channels==4
report={"status":"PILOT_NOT_APPROVED","version":"0.2","entrances":1,"flag_width_m":1.72,"flag_height_m":2.58,"freestyle":True,"reference":"EST-GR left panel",
"reference_sha256":"65d6ce933de9ff6f2878cc11b7f980ba51955d66bd3fb847ceb32a4f1e3b8d70",
"plot":plot,"blender":bpy.app.version_string,"samples":samples,"objects":len(scene.objects),
"seconds":round(time.monotonic()-t,2),"metadata":meta}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VC_PILOT_RESULT",json.dumps(report),flush=True)
