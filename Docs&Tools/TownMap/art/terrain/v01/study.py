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
if key in ('F1','F2'):
 fine=key=='F1'
 rect('Grout',mat('Grout',(.20,.126,.112) if fine else (.064,.041,.046)),-32,-32,64,64,-.04)
 if fine:
  marble=palette('Rose limestone',[(.62,.45,.34),(.66,.49,.39),(.58,.41,.32),(.64,.45,.36),(.55,.36,.29)],.17,.23)
  red=mat('Porphyry',(.27,.064,.043));gold=mat('Honey inlay',(.77,.37,.056));ivory=mat('Ivory',(.81,.63,.40))
  for j in range(-19,20):
   for k in range(-19,20):
    x,y=j*1.5,k*1.5
    tile('Pavement',pick(marble),x+.01,y+.01,1.48,1.48,0,.115,.014)
    square('Cabochons',red,x,y,.148,.003)
    square('Cabochons',gold,x,y,.075,.006)
  for x in [-9,1.5,9]:
   for w,m,z in [(.42,red,.01),(.31,gold,.013),(.20,ivory,.015)]:rect('Borders',m,x-w/2,-28,w,56,z)
   for j in range(-24,25):square('Borders',red,x,j,.135,.017)
  for y in [-12,0,12]:
   x=5.25
   for r,m,z in [(3.48,red,.02),(3.28,gold,.022),(3.08,ivory,.024),(2.93,red,.026),(2.8,marble[1],.028)]:square('Rosette',m,x,y,r,z)
   for j in range(8):
    a=j*pi/4
    for m,w,z,dist in [(red,.47,.031,1.85),(gold,.39,.033,1.74),(ivory,.22,.035,1.5)]:
     pts=[]
     for k in range(32):
      t=k*tau/32;d=.21+(dist-.21)*(.5-.5*cos(t));b=-w*sin(t)*(.82-.28*cos(t))
      pts.append((x+d*cos(a)-b*sin(a),y+d*sin(a)+b*cos(a)))
     flat('Rosette',m,pts,z)
   for r,m,z in [(.48,red,.04),(.38,gold,.042),(.21,ivory,.044)]:disk('Rosette',m,x,y,r,r,z,24)
 else:
  stones=palette('Setts',[(.32,.24,.21),(.39,.29,.26),(.27,.21,.205),(.32,.23,.195),(.43,.34,.30),(.29,.215,.21),(.24,.18,.18)],.29)
  for j in range(-60,61):
   y=j*.46;x=-27+u(-1,0)
   while x<27:
    w=u(.54,.91);tile('Setts',pick(stones),x,y,w-.022,.439,u(-.009,.008),u(.045,.09),.032,.014);x+=w
  for x in [1.1,7.7]:
   rect('Drain',L.mat_basic('Channel',(.11,.072,.062)),x-.36,-26,.72,52,.012)
   for j in range(-23,23):
    tile('Kerb',stones[4],x-.22,j,.44,.98,.088,.035,.021)
    for dx in [-.34,.235]:rect('Trim',stones[2],x+dx,j,.105,.96,.027)
if key=='F4':
 sea=mat('Harbour blue',(.026,.16,.29),.72,.27)
 rect('Water',sea,-30,-30,60,60,-.65)
 for i in range(1200):
  x=u(3.9,22);y=u(-24,20);w=u(.06,.68)
  flat('Wavelets',pick([L.mat_basic('Foam',(.44,.67,.72)),L.mat_basic('Blue',(.05,.29,.41))]),[(x-w,y-w),(x+.06,y-.06),(x+w,y+w)],-.63)
 rect('Underframe',mat('Tar',(.045,.017,.007)),-28,-28,32,56,-.075)
 wood=palette('Oak',[(.34,.139,.043),(.41,.19,.075),(.30,.12,.038),(.39,.17,.055),(.27,.102,.034)],.32,.52,'wood')
 iron=L.mat_basic('Iron',(.057,.039,.028))
 for j in range(-80,10):
  x=j*.4;y=-28+u(-4,0)
  while y<28:
   h=u(3.3,5.8)
   tile('Deck',pick(wood),x,y,.377,h-.026,0,.018,.012,.004)
   for yy in (y+.12,y+h-.14):
    for xx in (x+.076,x+.302):disk('Spikes',iron,xx,yy,.028,.028,.006,6)
   for k in range(3):
    a=x+u(.04,.33);b=y+u(.2,h-1.25)
    flat('Grain',wood[4],[(a,b),(a+.024,b+.35),(a,b+u(.55,1.22))],.005)
   y+=h
 for j in range(-24,25,4):
  L.box(3.6,j,-.56,4.2,j+3.99,.09,wood[2],bevel=.035)
  for z,r,h,m in [(-.75,.28,1.59,wood[1]),(.55,.30,.15,iron),(.02,.30,.14,iron),(.84,.24,.01,wood[3])]:
   bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=r,depth=h,location=(3.91,j,z+h/2));bpy.context.object.data.materials.append(m)
if key in ('F3','F5'):
 road=key=='F3'
 rect('Meadow',mat('Pasture',(.175,.304,.032),.51,.155),-30,-30,60,60,-.04)
 grass=palette('Blades',[(.042,.118,.007),(.11,.24,.016),(.25,.414,.02),(.48,.58,.048),(.39,.46,.037)])
 rocks=palette('Shale',[(.16,.135,.118),(.29,.25,.20),(.41,.36,.30),(.50,.45,.37)])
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
 def path(y):return 3.95+1.1*sin(.31*y)+.23*sin(.86*y)
 def tuft(x,y,h):
  for j in range(8):
   a=u(0,tau);dx,dy=cos(a)*h,sin(a)*h
   face('Grass',pick(grass),[(x+dx*.17,y+dy*.17,-.045),(x+dx*.17-dy*.27,y+dy*.17+dx*.27,-.045),(x+dx*.73+.04,y+dy*.73,h*u(.36,1.2))])
 if road:
  soil=palette('Loam',[(.195,.089,.033),(.37,.178,.068),(.48,.265,.116),(.435,.21,.076),(.31,.14,.044)],.46,.65)
  prev=[]
  for j in range(-130,131):
   y=j*.2
   row=[(path(y)+d+u(-w,w),y,z) for d,w,z in [(-2.6,.24,-.028),(-2,.13,.012),(-1.15,.055,.022),(-.98,.035,-.008),(-.76,.04,-.006),(-.6,.04,.027),(0,.14,.038),(.64,.04,.028),(.77,.03,-.01),(.98,.04,-.008),(1.15,.04,.022),(2,.135,.015),(2.6,.26,-.028)]]
   if prev:
    for k,index in enumerate([4,1,3,4,2,3,3,2,4,3,1,4]):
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
  tuft(x,y,u(.065,.345)*(.78+.36*cos(x*2+y)))
 for x,y,r in [(-9,6,.94),(1,-10,.81),(-11,-1,.49),(8,5,.65),(10,-3,.72),(-3,10,.5)]+([] if road else [(4,1,1.02),(-4,-7,.42),(1,7,.34)]):
  for k in range(7):
   a=k*2.39;d=r*(k>0)*u(.87,1.48)
   rock(x+d*cos(a),y+d*sin(a),r if k==0 else r*u(.2,.6))
  for k in range(60):
   a=u(0,tau);d=u(.85,1.9)*r;tuft(x+cos(a)*d,y+sin(a)*d,u(.17,.62))
 flowers=[L.mat_basic('Daisy',(.99,.93,.75)),L.mat_basic('Buttercup',(1,.61,.015)),L.mat_basic('Pink',(1,.135,.34))]
 for i in range(145):
  x=u(-21,15);y=u(-14,21)
  if (road and abs(x-path(y))<3.36) or (-8<x<.6 and -5<y<3):continue
  m=pick(flowers)
  for j in range(12):
   a=x+u(-.67,.67);b=y+u(-.64,.64);h=u(.14,.46)
   face('Stems',grass[1],[(a-.026,b,-.04),(a+.026,b,-.04),(a,b,h)])
   for k in range(4):disk('Petals',m,a+.059*cos(k*pi/2),b+.059*sin(k*pi/2),.063,.059,h+.002*k,5)
   disk('Pollen',flowers[1],a,b,.052,.054,h+.008,6)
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
