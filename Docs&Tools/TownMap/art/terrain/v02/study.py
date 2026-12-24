"""DEC-F terrain study. Run with bpy 4.5.17, one panel per process."""
import bpy,sys,random,math,json,hashlib
from pathlib import Path
from math import sin,cos,pi,tau
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here if (here/'lib.py').is_file() else here.parents[2]/'blender'))
import lib as L
key=sys.argv[-1]
assert key in ['F1','F2','F3','F4','F5']
random.seed(500+int(key[-1]))
u=random.uniform; pick=random.choice
def mat(name,c,contrast=.35,scale=.65,kind='plaster'):
 m=L.mat_textured(name,kind,tuple(t*(1-contrast) for t in c),tuple(t*(1+contrast) for t in c),scale=scale,bump=.15)
 for node in m.node_tree.nodes:
  if node.type=='VALTORGB':node.color_ramp.elements[0].position=.29;node.color_ramp.elements[1].position=.72
  if node.type=='TEX_NOISE':node.inputs['Detail'].default_value=3
 return m
def palette(name,cols,*args):return [mat(name+str(i),c,*args) for i,c in enumerate(cols)]
groups={}
def face(name,m,pts):
 v,f=groups.setdefault((name,m),([],[]))
 f.append(tuple(range(len(v),len(v)+len(pts))));v.extend(pts)
def flat(n,m,p,z):face(n,m,[(x,y,z) for x,y in p])
def rect(n,m,x,y,w,h,z):flat(n,m,[(x,y),(x+w,y),(x+w,y+h),(x,y+h)],z)
def disk(n,m,x,y,r,s,z,num=12):
 flat(n,m,[(x+r*cos(tau*j/num),y+s*sin(tau*j/num)) for j in range(num)],z)
def tile(n,m,x,y,w,h,z,c,b,rough=0):
 pts=[(x+c,y),(x+w-c,y),(x+w,y+c),(x+w,y+h-c),(x+w-c,y+h),(x+c,y+h),(x,y+h-c),(x,y+c)]
 outer=[(a+u(-rough,rough),d+u(-rough,rough),z-b) for a,d in pts]
 inner=[(a+(b if a<x+w/2 else -b),d+(b if d<y+h/2 else -b),z) for a,d,_ in outer]
 face(n,m,inner)
 for j in range(8):face(n,m,[outer[j-1],outer[j],inner[j],inner[j-1]])
def square(n,m,x,y,r,z):
 flat(n,m,[(x+r*cos(j*pi/2),y+r*sin(j*pi/2)) for j in range(4)],z)
def stroke(name,m,x,y,X,Y,w,z):
 a=math.atan2(Y-y,X-x);dx=-sin(a)*w/2;dy=cos(a)*w/2
 flat(name,m,[(x+dx,y+dy),(x-dx,y-dy),(X-dx,Y-dy),(X+dx,Y+dy)],z)
if key=='F1':
 stone=palette('Travertine',[(.72,.59,.409),(.62,.46,.30),(.68,.53,.377),(.65,.535,.41),(.76,.64,.49)],.22,.28)
 dark=mat('Black basalt',(.037,.042,.054));red=mat('Porphyry',(.31,.084,.035));honey=mat('Ochre',(.76,.38,.081));cream=mat('Ivory',(.91,.78,.55))
 rect('Bed',dark,-30,-30,60,60,-.038)
 for j in range(-19,19):
  for k in range(-19,19):
   x=j*1.6;y=k*1.6
   tile('Octagons',pick(stone),x+.018,y+.018,1.564,1.564,0,.248,.021)
   for r,m,z in [(.247,red,.002),(.159,honey,.004),(.091,dark,.006)]:square('Opus sectile',m,x,y,r,z)
 for x in [-11.2,1.6,9.6]:
  for w,m,z in [(1.74,dark,.01),(1.60,honey,.012),(1.43,red,.014),(1.22,cream,.016)]:rect('Frieze',m,x-w/2,-27,w,54,z)
  for j in range(-19,19):
   p=[(x+(a-2)*.22,j*1.54+b*.22) for a,b in [(4,0),(0,0),(0,5),(2,5),(2,2),(4,2),(4,7)]]
   for (a,b),(c,d) in zip(p,p[1:]):rect('Greek key',dark,min(a,c)-.105,min(b,d)-.105,abs(a-c)+.21,abs(b-d)+.21,.02)
   for k in range(7):rect('Tesserae',stone[2],x-.8,j*1.54+k*.22,.8*2,.014,.025)
 for y in range(-24,25,12):
  x=5.6
  for i,(r,m) in enumerate([(1.57,dark),(1.47,honey),(1.33,cream),(1.16,red),(1.065,dark)]):disk('Roundel',m,x,y,r,r,.03+i*.003,48)
  for k in range(16):
   a=k*pi/8
   def pt(d,b=0):return (x+d*cos(a)-b*sin(a),y+d*sin(a)+b*cos(a))
   for side,m in [(-1,honey),(1,cream)]:
    flat('Compass',m,[pt(0),pt(.43,.15*side),pt(.98 if k%2==0 else .63)],.05)
  disk('Heart',red,x,y,.23,.23,.06)
  disk('Heart',honey,x,y,.13,.13,.065)
if key=='F2':
 bed=mat('Mortar',(.055,.041,.045));rect('Base',bed,-30,-30,60,60,-.07)
 blocks=palette('Setts',[(.27,.20,.185),(.445,.34,.29),(.34,.26,.23),(.25,.213,.215),(.36,.285,.255)],.31,.45)
 slate=palette('Slate',[(.11,.102,.127),(.16,.143,.152),(.209,.169,.16)],.32)
 for j in range(-22,22):
  y=j*1.18
  for k in range(-28,28):
   x=k*.86
   if x<.86 or x>=7.74:tile('Pavement',pick(blocks),x,y+(k%2)*.59,.827,1.14,.074,.087,.038,.019)
 for j in range(-48,49):
  for k in range(15):
   x=1.30+k*.401;y=j*.51+.99*math.cos((x-4.1)*.86)+(k%2)*.255
   tile('Coursed street',pick(slate if k in [0,14] or j%7==0 else blocks),x,y,.369,.474,u(-.009,.024),.066,.04,.021)
 iron=mat('Iron',(.033,.023,.022))
 for x in [1.06,7.53]:
  for j in range(-22,22):
   tile('Curb',blocks[1],x-.215,j*1.17,.43,1.14,.147,.05,.034)
   if j%6==0:
    a=x+(.235 if x<3 else -.625)
    rect('Drain',iron,a,j*1.17,.39,1,.05)
    for k in range(6):rect('Grate',slate[1],a,j*1.17+.05+.16*k,.39,.069,.056)
 leaves=palette('Leaves',[(.69,.184,.023),(.76,.397,.05),(.363,.08,.022),(.19,.24,.02)])
 for i in range(38):
  x=pick([.53,1.65,7,8.15]);y=u(-18,16)
  for j in range(11):
   a=x+random.gauss(0,.27);b=y+random.gauss(0,.53)
   stroke('Leaves',pick(leaves),a,b,a+u(-.204,.21),b+u(-.18,.18),.097,.16)
if key=='F4':
 sea=mat('Water',(.012,.153,.245),.62,.12)
 rect('Sea',sea,-30,-30,60,60,-.81)
 foam=palette('Ripples',[(.065,.36,.48),(.47,.78,.86),(.028,.22,.33),(.015,.083,.15)])
 for j in range(3100):
  x=u(3.9,21);y=u(-20,17);w=u(.075,.6)
  flat('Glint',pick(foam),[(x-w,y-w),(x+.09,y-.09),(x+w,y+w)],u(-.80,-.77))
 iron=mat('Pitch',(.037,.022,.017))
 rect('Joists',iron,-29,-29,33,58,-.06)
 wood=palette('Oak',[(.325,.135,.041),(.44,.218,.088),(.275,.097,.039),(.38,.157,.045),(.203,.079,.031)],.28,.37)
 rope=mat('Hemp',(.57,.33,.129));light=mat('Wear',(.62,.343,.142))
 for j in range(-50,7):
  x=3.6+(j-7)*.675;y=-27+u(-4,0)
  while y<27:
   h=u(3.5,6.6)
   tile('Boards',pick(wood[:4]),x,y,.638,h-.05,0,.033,.024,.009)
   for yy in (y+.15,y+h-.21):
    for xx in (x+.108,x+.52):
     disk('Rivet',iron,xx,yy,.058,.058,.005,8)
     disk('Glint',wood[1],xx-.018,yy+.014,.021,.021,.008,6)
   a=x+u(.19,.46);b=y+u(1.1,h-1.15)
   for r,m in [(.092,wood[4]),(.063,wood[0]),(.041,iron)]:disk('Knot',m,a,b,r,r*2.35,.012-r*.06)
   for k in range(10):
    t=x+u(.042,.59);v=y+u(.2,h-1.55)
    flat('Fibres',pick([wood[4],wood[2],light]),[(t,v),(t+.033,v+.4),(t+u(-.02,.04),v+u(.66,1.51))],.003)
   y+=h
 def line(points,r,m):
  curve=bpy.data.curves.new('Mooring','CURVE');curve.dimensions='3D';curve.bevel_depth=r;curve.bevel_resolution=2
  sp=curve.splines.new('POLY');sp.points.add(len(points)-1)
  for p,co in zip(sp.points,points):p.co=(*co,1)
  ob=bpy.data.objects.new('Mooring',curve);L.COL.objects.link(ob);curve.materials.append(m)
 for j in range(-24,24,5):
  L.box(3.55,j,-.77,4.27,j+4.99,.09,wood[2],bevel=.035)
  for z,r,h,m in [(-1,.37,2.24,wood[4]),(.12,.398,.18,iron),(.99,.4,.16,iron),(1.24,.32,.018,wood[1]),(1.26,.205,.012,wood[2])]:
   bpy.ops.mesh.primitive_cylinder_add(vertices=16,radius=r,depth=h,location=(3.91,j,z+h/2));bpy.context.object.data.materials.append(m)
  line([(3.91+.393*cos(k*.24),j+.393*sin(k*.24),.5+.004*k) for k in range(101)],.061,rope)
  line([(3.91,j+k*.1,.74-.58*sin(pi*k/50)) for k in range(51)],.069,rope)
  if j%10==6:
   line([(2.56+(.12+k*.005)*cos(k*.21),j+.58+(.12+k*.005)*sin(k*.21),.085) for k in range(131)],.074,rope)
 for x in [-8,-2,3.04]:
  for j in range(-24,24,4):
   tile('Crossbeam',wood[4],x,j,.46,3.97,.058,.04,.021)
   for yy in [j+.21,j+3.74]:disk('Peg',iron,x+.23,yy,.097,.097,.065,8)
if key in ('F3','F5'):
 road=key=='F3'
 rect('Meadow',mat('Pasture',(.117,.261,.021),.71,.074),-30,-30,60,60,-.04)
 grass=palette('Blades',[(.042,.118,.007),(.11,.24,.016),(.25,.414,.02),(.48,.58,.048),(.39,.46,.037)])
 rocks=palette('Shale',[(.086,.067,.058),(.29,.25,.20),(.41,.36,.30),(.48,.395,.27)])
 def rock(x,y,r):
  a=u(0,tau);last=[]
  for h,w in [(-.09,1),(.35,.91),(.82,.48)]:
   ring=[]
   for j in range(7):
    t=j*tau/7+a;d=r*w*u(.77,1.15)
    ring.append((x+cos(t)*d+r*h*.22,y+sin(t)*d*.8,h*r-.022))
   if last:
    for j in range(7):face('Outcrops',pick(rocks[:2] if h<.5 else rocks[1:3]),[last[j-1],last[j],ring[j],ring[j-1]])
   last=ring
  face('Outcrops',rocks[3],last)
 def path(y):return 3.95+1.1*sin(.38*y)+.23*sin(.86*y)
 def tuft(x,y,h):
  for j in range(8):
   a=u(0,tau);dx,dy=cos(a)*h,sin(a)*h
   face('Grass',pick(grass),[(x+dx*.17,y+dy*.17,-.045),(x+dx*.17-dy*.27,y+dy*.17+dx*.27,-.045),(x+dx*.73+.04,y+dy*.73,h*u(.36,1.2))])
 if road:
  soil=palette('Loam',[(.22,.086,.023),(.37,.178,.068),(.525,.275,.109),(.435,.21,.076),(.31,.14,.044)],.39,.39)
  prev=[]
  for j in range(-130,131):
   y=j*.2
   row=[(path(y)+d+u(-w,w),y,z) for d,w,z in [(-2.6,.24,-.028),(-2,.13,.012),(-1.15,.055,.022),(-.98,.035,-.008),(-.76,.04,-.006),(-.6,.04,.027),(0,.14,.038),(.64,.04,.028),(.77,.03,-.01),(.98,.04,-.008),(1.15,.04,.022),(2,.135,.015),(2.6,.26,-.028)]]
   if prev:
    for k,index in enumerate([4,1,2,0,1,2,2,1,0,2,1,4]):
     face('Cart track',soil[index],[prev[k],prev[k+1],row[k+1],row[k]])
   prev=row
  for i in range(2100):
   y=u(-20,17);off=u(-2.62,2.62);x=path(y)+off
   r=u(.022,.122)
   if abs(off)>1.65 and i%6==0:rock(x,y,r*1.65)
   else:disk('Grit',pick(soil+rocks[1:3]),x,y,r,r*.65,u(.042,.049),5)
 for i in range(16600):
  x=u(-24,18);y=u(-18,24)
  if abs(x+y)>19 or not -29<x-y<29:continue
  if road and abs(x-path(y))<u(2.07,2.79):continue
  tuft(x,y,u(.13,.46)*(.78+.36*cos(x*2+y)))
 for x,y,r in [(-9,6,.94),(1,-10,.81),(-11,-1,.49),(8,5,.65),(10,-3,.72),(-3,10,.5)]+([] if road else [(4,1,1.53),(-4,-7,.42),(1,7,.34)]):
  for k in range(7):
   a=k*2.39;d=r*(k>0)*u(.87,1.48)
   rock(x+d*cos(a),y+d*sin(a),r if k==0 else r*u(.2,.6))
  for k in range(60):
   a=u(0,tau);d=u(.85,1.9)*r;tuft(x+cos(a)*d,y+sin(a)*d,u(.17,.62))
 flowers=[L.mat_basic('Daisy',(.99,.93,.75)),L.mat_basic('Buttercup',(1,.61,.015)),L.mat_basic('Pink',(1,.135,.34))]
 for i in range(74):
  x=u(-21,15);y=u(-14,21)
  if (road and abs(x-path(y))<3.36) or (-8<x<.6 and -5<y<3):continue
  m=pick(flowers)
  for j in range(12):
   a=x+u(-.67,.67);b=y+u(-.64,.64);h=u(.14,.46)
   face('Stems',grass[1],[(a-.026,b,-.04),(a+.026,b,-.04),(a,b,h)])
   for k in range(4):disk('Petals',m,a+.059*cos(k*pi/2),b+.059*sin(k*pi/2),.063,.059,h+.002*k,5)
   disk('Pollen',flowers[1],a,b,.052,.054,h+.008,6)
 leaf=palette('Dock leaves',[(.026,.117,.012),(.073,.22,.021),(.198,.359,.027),(.41,.537,.048)])
 lupin=palette('Lupin',[(.275,.033,.36),(.56,.126,.61),(.96,.436,.74),(.99,.78,.85)])
 def clump(x,y,h):
  for j in range(13):
   a=j*2.39;r=h*u(.54,1.08);dx=r*cos(a);dy=r*sin(a)
   base=(x,y,-.04);pt=(x+dx,y+dy,u(.24,.68)*h)
   mid=(x+dx*.47,y+dy*.47,pt[2]*.74+.09)
   c=pick([0,1,1,2])
   for sign in [-1,1]:
    edge=(mid[0]+sign*.16*dy,mid[1]-sign*.16*dx,mid[2]-.087)
    face('Foliage',leaf[c+(sign==1)],[base,mid,edge])
    face('Foliage',leaf[c+(sign==1)],[mid,pt,edge])
 def bloom(x,y):
  h=u(.66,1.4);d=u(-.235,.235)
  face('Stem',leaf[0],[(x-.051,y,-.04),(x+.051,y,-.04),(x+d,y,h)])
  for j in range(12):
   t=.45+j*.05;r=(1.42-t)*.126
   disk('Lupins',lupin[j//3],x+d*t+r*cos(j*2.4),y+r*sin(j*2.4),r,r,t*h,7)
 for i in range(620):
  x=u(-21,17);y=u(-17,21)
  if (road and abs(x-path(y))<2.8) or (-7<x<0 and -4<y<2):continue
  clump(x,y,u(.24,.76))
 for x,y in ([(-10,1),(-7,8),(1,-10),(8,6),(10,-3),(-1,-6),(0,11),(-14,4),(1,4)] if road else [(-10,8),(-5,9),(-12,-1),(-10,1),(3,.52),(4,2),(2,-9),(6,-6),(8,6),(-4,-7),(0,12),(1,7),(9,-2)]):
  for k in range(23):
   a=x+random.gauss(0,.84);b=y+random.gauss(0,.63)
   if road and abs(a-path(b))<2.66:continue
   clump(a,b,u(.39,.89))
   if k%2==0:bloom(a,b)
 if road:
  for i in range(390):
   y=u(-20,17);x=path(y)+pick([-1,1])*u(1.84,2.52)
   if i%3==0:tuft(x,y,u(.16,.42))
   else:rock(x,y,u(.081,.24))
  for i in range(140):
   y=u(-20,17);x=path(y)+u(-.46,.46)
   r=u(.04,.19)
   disk('Dust',pick(soil[1:4]),x,y,r,r*1.6,u(.041,.045),6)
for (name,m),(vs,fs) in groups.items():
 mesh=bpy.data.meshes.new(name);mesh.from_pydata(vs,[],fs);mesh.update()
 ob=bpy.data.objects.new(name,mesh);L.COL.objects.link(ob);mesh.materials.append(m)
from mathutils import Euler,Vector
R=Euler((pi/3,0,pi/4)).to_matrix()
pts=[tuple(R@Vector((x,y+1.6,0))) for x in [-12.799,12.799] for y in [-7.999,7.999]]
target=here/(key+'.png')
assert L.setup_render(str(target),samples=12,mode='map',margin=0,fit_points=pts,px_per_m=20)==(512,320)
s=L.S;s.cycles.max_bounces=2;s.render.image_settings.color_mode='RGB';s.render.filepath='//'+target.name
s['panel']=key;s['sheet']='DEC-F';s['status']='TERRAIN_STUDY_PENDING_REVIEW'
s.render.use_file_extension=True;s.render.resolution_percentage=100
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(target.with_suffix('.blend')),compress=True)
s.render.filepath=str(target);L.render()
