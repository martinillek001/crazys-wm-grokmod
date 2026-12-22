"""Golden Rose, Tier I — pilot v0.1. Reference EST-GR left panel.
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
plaster=L.mat_textured("GR_plaster","plaster",rgb("D5AE80"),rgb("B48664"),scale=.9,bump=.18)
wood=L.mat_textured("GR_timber","wood",rgb("503023"),rgb("85533B"),scale=1.3,bump=.2)
dark=mat("deep_brown","312020")
stone=L.mat_textured("GR_stone","stone",rgb("A79883"),rgb("74665D"),scale=.8,bump=.25)
cloth=mat("burgundy","841B35")
cloth2=mat("red","AB3048")
gold=mat("gold","D4AF37")
warm=L.mat_basic("GR_window",rgb("FFA52D"),emit=rgb("FFC05B"),emit_strength=2.2)
unlit=mat("unlit_window","463331")
tiles=[mat("tile_%s"%i,h) for i,h in enumerate(["842238","9D293F","B53A4D","742032","A52C44"])]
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
            B(x-.10,y-.10,zlo,x+.10,y+.10,zhi,wood,bevel=.018,name="corner_post")
    for z in (zlo+.10,zhi-.10):
        for y in (ya,yb):
            beam((xa,y,z),(xb,y,z),.22,wood)
        for x in (xa,xb):
            beam((x,ya,z),(x,yb,z),.22,wood)
    for x in (xa+(xb-xa)*.33,xa+(xb-xa)*.67):
        for y in (ya,yb):
            beam((x,y,zlo+.10),(x,y,zhi-.10),.17,wood)
    for y in (ya+(yb-ya)*.33,ya+(yb-ya)*.67):
        for x in (xa,xb):
            beam((x,y,zlo+.10),(x,y,zhi-.10),.17,wood)
# visible street windows and a simple panelled south door
for x in (x0+1.25,x1-1.25):
    L.window_y(x,y0,1.86,1.05,1.25,glass=warm,frame=wood)
    L.window_y(x,c,4.42,1.10,1.25,glass=warm if x>cx else unlit,frame=wood)
for y in (y0+1.15,y1-1.15):
    L.window_x(b,y,4.42,.95,1.25,glass=unlit if y<cy else warm,frame=wood)
L.window_x(x1,y1-1.10,1.92,.74,1.0,glass=warm,frame=wood)
for x in (x0+1.3,x1-1.3):
    L.window_y(x,d,4.42,.95,1.15,face=1,glass=unlit,frame=wood)
# South door and east-facing curtained entrance.
B(cx-.53,y0-.13,.46,cx+.53,y0-.025,2.48,dark,name="side_door")
for x in (cx-.47,cx+.47):
    beam((x,y0-.16,.48),(x,y0-.16,2.52),.15,wood)
ey=cy-.36
B(x1+.02,ey-.82,.46,x1+.12,ey+.82,2.65,dark,name="main_door")
for y in (ey-.85,ey+.85):
    beam((x1+.17,y,.42),(x1+.17,y,2.74),.19,wood)
beam((x1+.17,ey-.9,2.72),(x1+.17,ey+.9,2.72),.20,wood)
B(x1-.02,ey-1,.09,x1+.65,ey+1,.30,stone,bevel=.035,name="entry_step")
# Pleated drapery, tied at waist, with visible door opening.
for s in (-1,1):
    for i in range(6):
        f=(i+.5)/6
        zz=[.52,1.18,2.62]
        yy=[ey+s*(.64+.13*f),ey+s*(.64+.14*f),ey+s*(.07+.73*f)]
        xx=x1+.19+(.055 if i%2 else 0)
        verts=[(xx,yy[j]+dy,zz[j]) for j in range(3) for dy in (-.075,.075)]
        L.poly(verts,[(0,1,3,2),(2,3,5,4)],cloth if i%2 else cloth2,"curtain_fold")
    beam((x1+.26,ey+s*.63,1.18),(x1+.26,ey+s*.82,1.18),.055,gold)
# Awning over south windows and east main entrance, striped red cloth.
def awning(origin,u,v,width,depth,z):
    def p(i,j,k): return (origin[0]+u[0]*i+v[0]*j,origin[1]+u[1]*i+v[1]*j,k)
    n=10
    for i in range(n):
        lo=-width/2+i*width/n; hi=lo+width/n
        m=cloth2 if i%2 else cloth
        L.poly([p(lo,0,z),p(hi,0,z),p(hi,depth,z-.47),p(lo,depth,z-.47)],[(0,1,2,3)],m,"awning")
        L.poly([p(lo,depth,z-.47),p(hi,depth,z-.47),p(hi,depth,z-.60),p((lo+hi)/2,depth,z-.67),p(lo,depth,z-.60)],[(0,1,2,3,4)],m,"valance")
        beam(p(lo,depth,z-.58),p(hi,depth,z-.58),.026,gold)
    for i in (-width/2,width/2):
        beam(p(i,0,z),p(i,depth,z-.47),.09,wood)
        beam(p(i,0,z-1.0),p(i,depth,z-.47),.09,wood)
awning((x0+1.25,y0-.04),(1,0),(0,-1),2.25,1.04,2.94)
awning((x1+.05,ey),(0,1),(1,0),2.48,1.12,2.96)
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
    n=13; cols=14
    for i in range(n):
        dl=edge/n
        yy=cy+s*(i+.48)*dl
        zz=z+rise-(i+.48)*dl*slope+.055
        step=(b-a+2*e)/cols
        for j in range(cols):
            xx=a-e+(j+.5)*step
            o=B(-step*.485,-dl/(2*math.cos(angle))*.99,-.045,step*.485,dl/(2*math.cos(angle))*.99,.045,rng.choice(tiles),bevel=.012,name="roof_tile")
            o.location=(xx,yy,zz)
            o.rotation_euler=(-s*angle,0,0)
beam((a-e,cy,z+rise+.09),(b+e,cy,z+rise+.09),.23,tiles[0])
# Stone chimney and cap.
B(x0+.75,cy-.46,6.1,x0+1.48,cy+.32,8.62,stone,bevel=.025,name="chimney")
B(x0+.65,cy-.56,8.62,x0+1.58,cy+.42,8.80,stone,bevel=.025,name="chimney_cap")
B(x0+.81,cy-.39,8.80,x0+1.42,cy+.25,8.84,dark,name="chimney_opening")
# Hanging pointed burgundy sign, gold rim and rose drawn in gold geometry.
sx=x1+1.75; sy=y1-.24; top=4.75; bottom=3.0
beam((x1,sy,top+.15),(sx+.36,sy,top+.15),.13,wood)
L.sphere(sx+.38,sy,top+.15,.09,gold,sub=2)
def signpt(x,z): return (x,sy-.06,z)
outline=[signpt(sx-.49,top),signpt(sx+.49,top),signpt(sx+.49,bottom+.25),signpt(sx,bottom),signpt(sx-.49,bottom+.25)]
L.poly(outline,[(0,1,2,3,4)],cloth,"rose_sign")
for p,q in zip(outline,outline[1:]+outline[:1]):
    beam((p[0],p[1]-.02,p[2]),(q[0],q[1]-.02,q[2]),.045,gold)
def stroke(points,th=.05):
    for p,q in zip(points,points[1:]):
        beam((p[0],sy-.105,p[1]),(q[0],sy-.105,q[1]),th,gold)
rz=3.94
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
L.lantern(x0+.15,y0-.23,2.39,(0,-1),light=65)
L.lantern(x1+.24,ey-.98,2.39,(1,0),light=75)
L.street_lamp(-2.60,-6.76,light=90)
for x,y in [(-2.58,-5.24),(4.32,-6.55),(7.32,1.22)]:
    L.barrel(x,y,z=.09,r=.29,h=.66)
L.crate(-2.55,-4.32,s=.60,z=.09)
L.crate(7.23,-4.45,s=.55,z=.09)
# Save actual model and render; shared game camera, sun and anchor.
png=out/"golden_rose_tier_01.png"
L.setup_render(str(png),samples=samples)
scene=bpy.context.scene
scene.render.image_settings.file_format="PNG"
scene.render.image_settings.color_mode="RGBA"
bpy.ops.wm.save_as_mainfile(filepath=str(out/"golden_rose_tier_01.blend"))
t=time.monotonic()
L.render()
meta=json.loads(png.with_suffix(".json").read_text())
assert max(meta["width"],meta["height"])<=4096
img=bpy.data.images.load(str(png),check_existing=False)
assert img.channels==4
report={"status":"PILOT_NOT_APPROVED","reference":"EST-GR left panel",
"reference_sha256":"65d6ce933de9ff6f2878cc11b7f980ba51955d66bd3fb847ceb32a4f1e3b8d70",
"plot":plot,"blender":bpy.app.version_string,"samples":samples,"objects":len(scene.objects),
"seconds":round(time.monotonic()-t,2),"metadata":meta}
(out/"report.json").write_text(json.dumps(report,indent=2))
print("VC_PILOT_RESULT",json.dumps(report),flush=True)
