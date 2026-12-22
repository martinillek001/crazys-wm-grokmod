"""Temple geometry candidate v0.2. LOT-A r1c2. Not approved.
Run: blender -b --factory-startup --python-exit-code 1 --python this.py -- output 16
"""
import sys, math, json, random
from pathlib import Path
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"blender"))
import lib as L
args=sys.argv[sys.argv.index("--")+1:]
out=Path(args[0]).resolve()
out.mkdir(parents=True,exist_ok=True)
samples=int(args[1]) if len(args)>1 else 16
rng=random.Random(310)
B=L.box
beam=L.beam
def rgb(h):
    s=[int(h[i:i+2],16)/255 for i in (0,2,4)]
    return tuple(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in s)
def mat(n,h): return L.mat_basic("Temple_"+n,rgb(h))
stone=L.mat_textured("Temple_limestone","stone",rgb("E9D7BB"),rgb("C5B397"),scale=1.35,bump=.10)
trim=mat("ivory","F8E8CE")
slates=[mat("slate_%d"%i,h) for i,h in enumerate(["173D79","204985","244477","294E8D"])]
dark=mat("recess","513C38")
roof=mat("slate","173D79")
gold=mat("gold","E8B640")
blue=mat("banner","243D9A")
wood=mat("oak","754124")
glass=L.mat_basic("Temple_amber",rgb("FFB33B"),emit=rgb("FFB62E"),emit_strength=2.2)
glass2=L.mat_basic("Temple_yellow",rgb("FFE28A"),emit=rgb("FFC04B"),emit_strength=1.5)
leaf=mat("cypress","335622")
flower=mat("flower","FFF0CE")
# Exact existing plot; front toward market square (-Y).
B(-7,-9,0,7,7,.10,L.COBBLE,bevel=.02,name="plot")
B(-4.9,-3.9,.10,4.9,5.9,.65,stone,bevel=.04,name="foundation")
B(-3.3,-3.5,.65,3.3,5.6,8.0,stone,name="nave")
B(-4.8,-3.2,.65,-3.3,5.5,5.9,stone,name="west_aisle")
B(3.3,-3.2,.65,4.8,5.5,5.9,stone,name="east_aisle")
for y in (-3.5,5.6):
    L.gable_tri_y(y,-3.3,3.3,8.0,4.1,stone)
L.tiled_roof_y(-3.3,3.3,-3.5,5.6,8.0,4.1,roof,overhang=.24,row=.36)
# Staggered individual slate tiles on the main roof.
angle=math.atan2(4.1,3.3)
for sign in (-1,1):
    for i in range(13):
        dx=(i+.45)*3.54/13
        for j in range(19):
            yy=-3.65+(j+.5*(i%2))*9.35/19
            if yy>5.72: continue
            o=B(-.145,-.235,-.035,.145,.235,.035,rng.choice(slates),bevel=.012,name="roof_tile")
            o.location=(sign*dx,yy,12.1-dx*4.1/3.3+.14)
            o.rotation_euler=(0,sign*angle,0)
# Side aisle lean-to roofs with individual seams.
for s in (-1,1):
    for i in range(7):
        a=3.25+i*.25;b=a+.29
        L.poly([(s*a,-3.45,7.1-(a-3.25)*.85),(s*b,-3.45,7.1-(b-3.25)*.85),(s*b,5.75,7.1-(b-3.25)*.85),(s*a,5.75,7.1-(a-3.25)*.85)],[(0,1,2,3)],roof,"aisle_roof")
# Strong facade gable outline and tall pinnacles.
for s in (-1,1):
    beam((s*3.48,-3.83,7.9),(0,-3.83,12.35),.24,trim)
    beam((s*3.0,-3.85,8.0),(0,-3.85,11.8),.13,stone)
    for x,y,h,r in [(s*2.85,-3.45,10.15,.48),(s*4.65,-2.8,7.9,.54),(s*4.42,5.15,10.8,.53)]:
        B(x-r,y-r,.65,x+r,y+r,h,stone,bevel=.035,name="pinnacle_tower")
        for z in (2.1,5.4,h-.35):
            B(x-r-.12,y-r-.12,z,x+r+.12,y+r+.12,z+.19,trim,bevel=.025)
        L.pyramid_roof(x-r-.04,y-r-.04,x+r+.04,y+r+.04,h,3.65,roof)
        L.sphere(x,y,h+3.68,.105,gold,sub=2)
        L.cyl(x,y,h+3.65,h+4.03,.055,gold,r2=.015)
        for xx in (x-r+.04,x+r-.04):
            B(xx-.065,y-r-.065,.7,xx+.065,y-r+.04,h-.25,trim,bevel=.018)
        L.window_y(x,y-r-.025,h-1.0,.38,.9,glass=dark,frame=trim)
    for y in (-1.6,.8,3.2):
        x=s*4.83
        L.arch_opening(y,x,1.8,.95,3.3,m=trim,inner=glass,axis="x",face=s)
        B(x-.20,y+1.0,.65,x+.20,y+1.48,5.8,stone,bevel=.025,name="buttress")
    L.arch_opening(s*3.91,-3.24,1.65,.85,3.5,m=trim,inner=glass)
# Central pointed portal: front plane polygon plus stone ribs.
def panel(points,y,m,name):
    return L.poly([(x,y,z) for x,z in points],[tuple(range(len(points)))],m,name)
def gothic(cx,bottom,w,spring,peak,y,m,name):
    pts=[(cx-w/2,bottom),(cx+w/2,bottom),(cx+w/2,spring)]
    for i in range(1,13):
        t=i/12
        pts.append((cx+w/2*(1-t),spring+(peak-spring)*math.sin(t*math.pi/2)))
    for i in range(1,13):
        t=i/12
        pts.append((cx-w/2*t,spring+(peak-spring)*math.cos(t*math.pi/2)))
    panel(pts,y,m,name)
    return pts
gothic(0,.66,3.55,3.30,5.35,-3.57,trim,"portal_outer")
gothic(0,.70,3.05,3.22,4.99,-3.68,dark,"portal_recess")
gothic(0,.75,2.48,3.0,4.50,-3.78,wood,"main_door")
for x in (-.77,-.36,.36,.77):
    beam((x,-3.84,.85),(x,-3.84,2.94),.055,dark)
beam((0,-3.87,.82),(0,-3.87,4.38),.09,dark)
for x in (-.25,.25):
    L.sphere(x,-3.92,1.95,.085,gold,sub=2)
for z in (1.0,2.8):
    beam((-1.16,-3.85,z),(1.16,-3.85,z),.075,gold)
for i in range(4):
    B(-2.1+i*.09,-5.7+i*.44,.10,2.1-i*.09,-3.5,.25+i*.13,trim,bevel=.035,name="entry_step")
# Large illuminated rose window and geometric petal tracery.
rz=7.65
def disk(radius,y,m):
    bpy.ops.mesh.primitive_cylinder_add(vertices=64,radius=radius,depth=.09,location=(0,y,rz),rotation=(math.pi/2,0,0))
    return L.link(bpy.context.object,m)
disk(1.69,-3.61,trim)
disk(1.45,-3.72,dark)
disk(1.30,-3.81,glass)
def ring(rad,th,y,m):
    bpy.ops.mesh.primitive_torus_add(major_segments=48,minor_segments=8,major_radius=rad,minor_radius=th,location=(0,y,rz),rotation=(math.pi/2,0,0))
    L.link(bpy.context.object,m)
ring(1.35,.07,-3.90,gold)
ring(.29,.055,-3.93,gold)
for k in range(10):
    a=math.tau*k/10
    pts=[]
    for i in range(17):
        t=math.tau*i/16
        radial=.76+.49*math.cos(t); tang=.21*math.sin(t)
        pts.append((radial*math.cos(a)-tang*math.sin(a),-3.96,rz+radial*math.sin(a)+tang*math.cos(a)))
    for p,q in zip(pts,pts[1:]): beam(p,q,.055,gold)
L.cross_y(0,-3.9,12.45,s=1.65,m=gold)
# Blue-and-gold pointed banners, cross emblems, two small flanking statues.
for s in (-1,1):
    x=s*2.45;y=-4.25
    pts=[(x-.72,6.45),(x+.72,6.45),(x+.72,3.75),(x,3.15),(x-.72,3.75)]
    beam((x-.86,y,6.5),(x+.86,y,6.5),.12,gold)
    panel(pts,y,blue,"banner")
    for p,q in zip(pts,pts[1:]+pts[:1]):
        beam((p[0],y-.03,p[1]),(q[0],y-.03,q[1]),.06,gold)
    beam((x,y-.08,4.05),(x,y-.08,6.05),.16,gold)
    beam((x-.49,y-.08,5.38),(x+.49,y-.08,5.38),.16,gold)
    x=s*2.85;y=-5.0
    B(x-.48,y-.48,.1,x+.48,y+.48,.35,trim,bevel=.03)
    B(x-.34,y-.34,.35,x+.34,y+.34,1.05,stone,bevel=.03)
    B(x-.46,y-.46,1.05,x+.46,y+.46,1.23,trim,bevel=.03)
    L.cyl(x,y,1.23,2.18,.34,trim,verts=20,r2=.21)
    for k in range(8):
        a=k*math.tau/8
        beam((x+.30*math.cos(a),y+.30*math.sin(a),1.27),(x+.19*math.cos(a),y+.19*math.sin(a),2.13),.055,stone)
    L.sphere(x,y,2.23,.26,trim,sub=2,scale=(1,.72,.68))
    L.sphere(x,y,2.61,.19,trim,sub=3,scale=(.88,.87,1.2))
    L.sphere(x,y+.07,2.66,.22,stone,sub=2,scale=(1,.76,1.13))
    L.sphere(x,y-.16,2.59,.055,trim,sub=2,scale=(.7,1,.85))
    for k in (-1,1):
        beam((x+k*.22,y,2.25),(x+k*.10,y-.26,1.96),.17,trim)
    L.lantern(s*1.83,-3.94,1.85,(0,-1),light=80)
# Narrow cypresses and modest cream flower gardens inside plot.
for s in (-1,1):
    for y,h in [(-2.8,5.4),(1.8,4.7),(4.5,4.2)]:
        x=s*5.9
        L.cyl(x,y,.10,.9,.13,wood)
        for i in range(9):
            z=.65+i*(h-.65)/9
            rad=.65*(1-i*.085)
            L.sphere(x+rng.uniform(-.09,.09),y+rng.uniform(-.09,.09),z,rad,leaf,sub=2,scale=(.83,.86,1.15))
            for k in range(3):
                a=k*math.tau/3+i*1.7
                L.sphere(x+.34*rad*math.cos(a),y+.34*rad*math.sin(a),z,.54*rad,L.LEAF,sub=1,scale=(.8,.8,1.65))
    x=s*4.9;y=-5.6
    B(x-1.0,y-.8,.1,x+1.0,y+.8,.37,stone,bevel=.05,name="planter")
    for i in range(28):
        xx=x+rng.uniform(-.78,.78); yy=y+rng.uniform(-.55,.55); zz=rng.uniform(.48,.8)
        L.sphere(xx,yy,zz,.28,L.LEAF,sub=1)
        if i%2==0:
            for k in range(5):
                a=k*math.tau/5
                L.sphere(xx+.10*math.cos(a),yy+.10*math.sin(a),zz+.22,.09,flower,sub=2)
            L.sphere(xx,yy,zz+.27,.06,gold,sub=2)
# Architectural relief: pale corner pilasters and continuous facade bands.
for side in (-1,1):
    x=side*1.83
    B(x-.10,-3.75,.65,x+.10,-3.49,6.4,trim,bevel=.025,name="facade_pilaster")
    for yy in (-.35,2.05,4.45):
        x=side*4.85
        B(x-.12,yy-.12,.65,x+.12,yy+.12,5.85,trim,bevel=.025,name="aisle_pilaster")
    beam((side*4.85,-3.25,5.75),(side*4.85,5.5,5.75),.18,trim)
    beam((side*4.85,-3.25,1.35),(side*4.85,5.5,1.35),.14,trim)
png=out/"temple_v02.png"
L.setup_render(str(png),samples=samples,px_per_m=40)
scene=bpy.context.scene
scene.render.image_settings.file_format="PNG"
scene.render.image_settings.color_mode="RGBA"
scene.view_settings.exposure=.55
# Geometry approval preview uses the same selective contour technique as Golden Rose.
ink=bpy.data.collections.new("Ink architecture")
scene.collection.children.link(ink)
for ob in list(scene.objects):
    if ob.type=="MESH" and not ob.name.startswith(("shadowcatcher","plot","roof_tile")):
        ink.objects.link(ob)
scene.render.use_freestyle=True
fs=bpy.context.view_layer.freestyle_settings
ls=fs.linesets[0] if len(fs.linesets) else fs.linesets.new("Architecture")
ls.select_by_collection=True
ls.collection=ink
ls.select_silhouette=True
ls.select_border=True
ls.select_crease=True
ls.select_external_contour=True
ls.select_material_boundary=False
if ls.linestyle is None: ls.linestyle=bpy.data.linestyles.new("Temple ink")
ls.linestyle.color=(.10,.038,.025)
ls.linestyle.thickness=1.35
bpy.ops.wm.save_as_mainfile(filepath=str(out/"temple_v02.blend"))
L.render()
meta=json.loads(png.with_suffix(".json").read_text())
assert max(meta["width"],meta["height"])<=4096
img=bpy.data.images.load(str(png),check_existing=False)
assert img.channels==4
(out/"report.json").write_text(json.dumps({"status":"GEOMETRY_CANDIDATE_NOT_APPROVED","asset":"temple","version":"0.2","reference":"LOT-A r1c2","reference_sha256":"21f26d697c7ade69ee3e54a367d07525bb7ec88bb5db213d470efd74704f00d9","plot":[-7,-9,7,7],"samples":samples,"metadata":meta,"objects":len(scene.objects)},indent=2))
