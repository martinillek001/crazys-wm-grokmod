"""Registered, non-interactive district houses. Test footprints in local metres."""
from kit import *

dims={'R1':(5,6),'U1':(7,9),'M2':(6,8),'L4':(4.5,5.5),'H4':(7,10)}


def body(w,d,h,m,trim=beam,level=3.12):
    box(0,0,.025,w,d,h-.025,m,'Walls')
    box(0,0,.02,w+.12,d+.12,.40,stone,'Walls')
    if h>4.8:
        box(0,0,level,w+.20,d+.20,.16,trim,'Eaves')
    box(0,0,h-.19,w+.20,d+.20,.22,trim,'Eaves')


def build(id,new,spaced=False):
    w,d=dims[id]
    a,b=w/2,d/2
    if id=='R1':
        body(w,d,6.12,pink,pale)
        roof(0,0,6.16,w+.62,d+.62,1.97,'rose',.74)
        dormer(.56,-b+.45,6.46,'rose',cream,1.08)
        chimney(-1.38,.88,6.52,1.98,pale)
        door(-.95,-b,.15,1.24,2.52)
        window(1.13,-b,1,.95,1.43,shutters=True)
        for x in (-1.05,1.05):
            window(x,-b,3.98,1.03,1.53,flowers=True,shutters=True)
        with local(-a,0,0,-pi/2):
            for x in (-1.37,1.37):
                for z in (1,3.98):
                    window(x,0,z,1,1.44,shutters=True)
            bench(1.20,-.44,.02)
            lamp(-2.66,0,2.47)
        for x in (-1.96,2.42):
            lamp(x,-b,2.3)
        for x in (-2.11,.48,1.96):
            planter(x,-b-.41,0,.75)
        trail(-a-.04,-b-.05,.24,5.65)
        if new:
            for x in (-2.28,-1.62,-.91,-.36):
                bloom(x,-b-.24,3.29+.12*sin(x*5),.23)
            with local(-a,0,0,-pi/2):
                for i in range(14):
                    bloom(2.94-i*.23,-.19,3.20+sin(i*.67)*.14,.24)
                for x in (-2.48,.02,2.50):
                    planter(x,-.45,.02,.72)
                trail(2.61,-.12,2.55,3.1)
            for x in (-1.05,1.05):
                for t in (-.26,.26):
                    box(x+t,-b-.17,3.98,.034,.06,1.53,oak,"Sash")
                box(x,-b-.12,5.61,1.37,.22,.115,pale,"Lintels")
                for i in range(4):
                    bloom(x-.51+i*.34,-b-.42,3.98+.095*sin(i*3),.20)
            box(1.13,-b-.35,.08,1.28,.6,.54,stone,"Props")
            for i in range(6):
                bloom(.51+i*.23,-b-.42,.73,.265)
            box(0,0,3.27,w+.08,d+.08,.055,oak,"Eaves")
            box(0,0,5.76,w+.14,d+.14,.12,pale,"Eaves")
            lamp(.038,-b,2.27,34)
            for j in range(10):
                for x in (-a,a):
                    box(x,-b,j*.54+.44,.32,.32,.49,pale,"Quoins")
            for k in range(3):
                box(-.95,-b-.28,.028+k*.045,1.76-k*.08,.69-k*.12,.063,pale,"Stairs")
    elif id=='U1':
        body(w,d-1.6,5.75,pale,pale)
        y=-b+.8
        roof(0,0,5.8,w+.64,d-.96,2.25,'slate',.81)
        dormer(1.47,y+1.04,6.37,'slate',pale,1.14)
        dormer(-1.06,y+.82,6.26,'slate',pale,.76)
        chimney(-2.04,1.1,6.41,1.99,pale)
        door(1.26,y,.46,1.38,2.42)
        pediment(1.26,y-.27,3.04,2.28)
        for k in range(3):
            box(1.26,y-.64+.13*k,.02+k*.14,2.16-k*.12,1.32-k*.26,.15,pale,'Stairs')
        for x in (.12,2.43):lamp(x,y,2.42)
        window(-1.31,y,1,1.14,1.55,pale,False,True)
        window(-1.41,y,3.91,.92,1.03,pale)
        with local(-a,0,0,-pi/2):
            for x in (-2,1.66):
                for z in (1,3.76):window(x,0,z,1,1.44,pale)
        for x in (-3.46,-.08,2.69,3.47):
            box(x,-b-.52,0,.39,.39,1.15,pale,'Pillars')
            box(x,-b-.52,1.14,.49,.49,.13,pale)
        box(-1.76,-b-.52,0,3.32,.28,.61,pale)
        box(-1.76,-b-.26,.42,3.23,.61,.53,leaves[1],"Leaves")
        cypress(-a-.42,1.91,5)
        planter(-2.98,-b,.1,1.17)
        trail(-a,y-.08,.38,5.2,[leaves[1]])
    elif id=='M2':
        high=6.49
        box(0,.27,.12,w-1.6,d-1.92,3.17,cream,'Walls')
        box(0,0,3.27,w,d,high-3.27,cream,'Walls')
        roof(0,0,high,w+.55,d+.48,2.04,'slate',.65)
        for x in (-1.44,1.44):dormer(x,-b+1.08,high+.43,'slate',cream)
        chimney(-1.85,.85,high+.64,1.84)
        arcade(-b,0,w,2.98,3)
        with local(-a,0,0,-pi/2):arcade(0,0,d,2.98,4)
        door(0,-b+1.23,.04,1.27,2.57,False)
        for sign in (-1,1):
            window(1.47*sign,-b+1.23,.85,.98,1.61)
            planter(sign*2.83,-b-.47,.04,.86)
        for angle,width,yy,count in ((0,w,-b,3),(-pi/2,d,-a,4)):
            with local(rot=angle):
                for i in range(count):
                    x=-width/2+(i+.5)*width/count
                    if not spaced:
                        window(x,yy,4.13,1.03,1.62,flowers=i%2==0)
                    elif not angle:
                        window(x,yy,4.25,.84,1.34,flowers=i!=1)
                    elif i in (0,3):
                        window(x*.86,yy,4.25,.89,1.34,flowers=True)
                    else:
                        # Two plaster panels with short knee braces above the walk.
                        sign=-1 if i==1 else 1
                        rod((0,yy-.12,4.76),(sign*1.25,yy-.12,5.99),.155,beam)
                    box(x-width/count/2,yy-.067,3.31,.15,.13,3.23,beam,'Beams')
                box(0,yy-.09,3.51,width+.2,.22,.17,beam,'Beams')
        lamp(1.06,-b,2.06)
    elif id=='L4':
        box(.1,.37,.04,w-.44,d-.46,5.58,wear,'Walls')
        box(-.41,-.49,2.88,w-.18,d-.29,2.65,oak,'Walls')
        roof(-.41,-.49,5.56,w+.55,d+.35,1.4,'worn',0)
        chimney(-1,.47,5.95,1.5,ash)
        box(1.95,.76,1.56,1.42,2.93,4.49,wear,'Walls')
        roof(1.95,.76,6.08,1.83,3.33,.68,'worn',0)
        door(.48,-b+.60,.12,1.03,2.18,False)
        lamp(-.34,-b+.60,1.98)
        for x in (-1.48,.21):window(x,-b-.345,3.55,.74,1.13,shutters=True,lit=x<0)
        with local(-a-.32,-.49,0,-pi/2):
            gable(0,0,5.5,d-.28,1.4,.15,oak)
            window(0,0,3.54,.79,1.1)
            box(0,-.48,0,3.47,1.35,2.47,beam,'Walls')
            window(.65,-1.16,.83,.76,1.09)
            for i in range(10):
                u=i*.37-1.85
                prism('Patches',[(u,0,2.83),(u+.36,0,2.83),(u+.36,-1.65,2.21),(u,-1.65,2.21)],(0,0,-.08),rng.choice([oak,beam,wear]))
        for i in range(11):
            x=-2.46+i*.45
            f=-b-rng.uniform(.72,1.05)
            prism('Patches',[(x,-b+.04,3.05),(x+.44,-b+.04,3.05),(x+.44,f,2.61),(x,f,2.61)],(0,0,-.10),oak if i!=4 else blue)
        for x in (-2.41,-.75,1.64):box(x,-b-.38,2.81,.145,.16,2.75,beam,'Beams')
        cargo(-1.27,-b-.08,barrel=True)
        cargo(-2.06,-b-.48,s=.78)
    elif id=='H4':
        body(w-1.12,d-1.1,5.04,oak,beam,3.27)
        y=-b+.55
        roof(0,0,5.08,w-.39,d-.35,2.47,'harbour',0,True)
        gable(0,y,5.02,w-1.12,2.47,d-1.1,oak)
        for side in (-1,1):
            x=side*1.04
            box(x,y-.08,.10,2.05,.2,3.62,beam,'Doors')
            box(x,y-.201,.27,1.73,.11,3.31,oak,'Doors')
            for z in (.3,1.86,3.46):
                box(x,y-.28,z,1.81,.11,.14,beam,'Doors')
            for z in (.29,3.55):rod((x+side*.88,y-.37,z),(x-side*.84,y-.37,1.92),.21,beam)
        window(0,y,4.42,1.12,1.38,beam,False,False,True)
        box(0,y-.12,4.03,4.47,.65,.185,beam,'Eaves')
        lamp(-2.49,y,2.76)
        with local(-a+.56,0,0,-pi/2):
            for x in (-2.9,0,2.9):
                window(x,0,3.50,.96,1.19)
                box(x-1.42,0,.13,.17,.22,4.92,beam,'Beams')
            box(1,-.82,2.55,5,1.64,.15,oak,'Eaves')
            for x in (-1.32,3.32):box(x,-1.55,0,.14,.14,2.63,beam)
            cargo(2,-.61)
            cargo(.93,-.62,barrel=True)
        box(2.59,y-.15,.05,.22,.27,5.78,beam)
        rod((2.59,y-.15,5.8),(4.5,y-.29,6.85),.27,oak)
        rod((2.59,y-.15,4.45),(3.86,y-.25,6.52),.26,beam)
        rod((4.38,y-.28,6.83),(4.38,y-.28,4.48),.06,iron)
        cargo(2.88,y-.57,0,.97,True)
    if not new:return
    if id=='U1':
        window(1.29,y,4.14,.91,1.02,pale,True,True)
        for x in (-a,a):
            for i in range(10):
                box(x,y,.41+i*.52,.37,.31,.49,stone,'Quoins')
        for x in (-2.45,-1.69,-.88):
            bloom(x,-b-.26,1.03,.39,[white])
        with local(-a,0,0,-pi/2):
            box(0,-.55,0,6.53,.81,.42,pale,'Props')
            for i in range(14):bloom(-3+i*.46,-.57,.69,.43,[white,leaves[1]])
            trail(2.94,-.21,.91,4.89,[leaves[1]])
            lamp(.21,0,2.4)
        railing(3.05,-b-.52,0,.8,iron)
        box(0,0,5.38,w+.22,d-1.42,.12,pale,'Eaves')
    elif id=='M2':
        box(0,0,.014,w+.47,d+.47,.12,stone,'Stairs')
        with local(-a+.8,0,0,-pi/2):
            for x in ((-1.6,1.6) if spaced else (-1.84,.01,1.84)):window(x,0,.75,1,1.6,beam,False,True)
            lamp(-.97,0,2.37,45)
            cargo(-2.51,-.66,.14,.83,True)
        for s in (-1,1):
            lamp(s*.85,-b+1.23,1.69,56)
            if not spaced:
                for x in (-2,0,2):box(x+s*.29,-b-.18,4.13,.052,.045,1.62,oak,'Sash')
            else:
                box(s*2,-b-.17,5.7,1.28,.25,.107,pale,'Lintels')
        for angle,width,yy in ((0,w,-b),(-pi/2,d,-a)):
            with local(rot=angle):
                box(0,yy-.1,5.99,width+.16,.17,.17,beam,'Beams')
                for i in range(int(width/2)):
                    x=-width/2+1+2*i
                    for t in (-1,1):
                        rod((x+t*.95,yy-.14,5.99),(x+t*.61,yy-.14,6.43),.12,beam)
    elif id=='L4':
        lamp(.99,-b-.39,2.18,62)
        for x in (-2.42,1.63):box(x,-b-.41,0,.19,.19,2.8,beam,'Beams')
        with local(-a-.32,-.49,0,-pi/2):
            box(0,-.09,5.39,5.26,.15,.19,beam,'Beams')
            for x in (-2.31,-.82,.85,2.36):box(x,-.1,2.88,.17,.23,2.65,beam,'Beams')
            window(-1.59,0,3.55,.64,1.03,lit=False)
            window(1.61,0,3.55,.68,1.08)
            cargo(-.81,-1.52,0,.78,True)
            lamp(-.28,-1.17,1.77)
            for i in range(7):box(-1.48+i*.48,-1.2,.03,.45,.16,.34,ash,'Quoins')
        for i in range(6):box(-1.63+i*.217,-b-.43,3.17,.17,.09,.16,wear,'Patches')
    elif id=='H4':
        for i in range(9):
            def hook(j):
                ang=pi*1.63*j/9
                return (4.38+.23*sin(ang),y-.28,4.48+.23*(cos(ang)-1))
            rod(hook(i),hook(i+1),.115,iron)
        cargo(-3.06,y-.64,0,1.04)
        cargo(-3.06,y-.64,1.04,.74,True)
        lamp(2.4,y-.19,2.72,43)
        for x in (-2.66,-1.83,-1.07,1.07,1.83,2.66):
            box(x,y-.07,4.29,.21,.18,2.82-abs(x)*.79,blue,'Cladding')
        with local(-a+.56,0,0,-pi/2):
            door(-2.62,0,.15,1.09,2.32,False)
            lamp(-1.74,0,2.18)
            cargo(-.91,-.76,0,.81,True)
            for i in range(10):
                x=-1.24+i*.50
                prism('Canvas',[(x,0,3.03),(x+.502,0,3.03),(x+.502,-1.83,2.63),(x,-1.83,2.63)],(0,0,-.06),blue if i%2 else cream)


dims.update({k:v for v,ids in [((5,6),'R2 M1 L3 H1'),((5.5,7),'R3 L2 H2'),((6,8),'R4 R5 M3 M4 M5 M6 L5 H3'),((7,9),'U2 U3 U4 U5'),((4,4.5),'L1'),((7,10),'H5')] for k in ids.split()})
pilot=build


def build(id,new,spaced=False,center_sides=False):
    if spaced and id in ("H2","H3","H4","H5"):
        harbour_house(id)
        return
    if id in ('R1','U1','M2','L4','H4'):
        pilot(id,new,spaced)
        return
    if spaced and id=='R4':
        terrace_house(center_sides)
        return
    small=spaced and id in ('U4','M1','M4')
    pane=L.mat_basic('Honey glass',srgb('D17C31'),emit=srgb('FFAE4B'),emit_strength=.64) if small else None
    if spaced and id=='M5':
        corner_shop()
        return
    if spaced and id=='M6':
        covered_stall()
        return
    if spaced and id in ('L1','L3','H1'):
        modest_house(id)
        return
    if spaced and id=='M3':
        bakery()
        return
    W,D=dims[id]
    rose,upper,market,low,sea=[id.startswith(c) for c in 'RUMLH']
    key='rose' if rose else 'slate' if upper and id!='U3' or id=='M5' else 'harbour' if id in ('H1','H2') else 'worn' if id=='L2' else 'rust'
    w=W-.32
    d=D-({'U3':3.3,'U5':2.7,'H2':2.8,'M4':2.5,'M6':2.2,'R4':1.9,'H5':1.8}.get(id,1.12))
    a,y=w/2,-d/2
    h={'M3':4.06,'L1':3.5,'H1':3.83,'L5':7.34,'R3':6.9,'U5':7.16}.get(id,6.12)
    g=id in ('R4','M1','M3','M4','M6','L1','H1','H2','L2','H5')
    m=pink if rose else pale if upper else cream if market else wear if low else blue
    trim=pale if upper or rose else beam
    rise=1.89 if g else 2.13
    body(w,d,h,m,trim)
    roof(0,0,h,w+.59,d+.61,rise,key,0 if g else .72,g and id not in ('L2','H2','H5'))
    if g:
        if id in ('L2','H2','H5'):
            with local(-a,0,0,-pi/2):gable(0,0,h-.04,d,rise,w,m)
        else:
            gable(0,y,h-.05,w,rise,d,m)
            if small:
                # Shuttered attic vent, with a timber king post above it.
                box(0,y-.09,h+.14,.51,.12,.62,beam)
                for x in (-.15,0,.15):box(x,y-.17,h+.21,.097,.06,.47,oak)
                box(0,y-.1,h+.76,.14,.16,.99,beam,'Beams')
                for sign in (-1,1):
                    rod((sign*.42,y-.13,h),(sign*1.39,y-.13,h+.91),.147,beam)
            else:window(0,y,h+.12,.67,.91,beam,False,id=='R4')
    if spaced and id=='R5':
        with local(-a+.46,-1.15,h+.38,-pi/2):
            dormer(0,0,0,key,m,.87)
    elif id in ('R5','U4','L3','H2','H5','M5','U5'):
        for x in ((-1.42,1.42) if id in ('R5','U5','M5','H5') else (.68,)):
            dormer(x,y+.73,h+.54,key,m)
    chimney(-a+.76,.8,h+.47,1.82,pale if not low else ash)
    entry={'M3':0,'M1':.89,'M4':-.83,'R2':.92,'R3':-1.22,'L1':.14,'H2':1.27,'H3':-1.17,'M6':1.11}.get(id,0)
    Z=.88 if id=='U5' else .17
    door(entry,y,Z,1.49 if upper else 1.15,2.52 if upper else 2.29,id not in ('M1','H1','L1','L2','H2','M6','M3'),trim if not low else stone)
    lamp(entry-.95,y,2.21)
    for angle,width,yy in ((0,w,y),(-pi/2,d,-a)):
        with local(rot=angle):
            if spaced and id=='R5':
                # Leave the projecting bay as the only upstairs feature on the front.
                for side in (-1,1):
                    x=side*(1.68 if angle else 1.86)
                    window(x,yy,.98,.79,1.26,pale,False,True)
                    if angle:
                        window(x,yy,4.01,.71,1.04,beam,True)
                        box(x,yy-.16,5.17,1.12,.24,.125,pale,'Lintels')
                for edge in (-width/2+.18,width/2-.18):
                    box(edge,yy-.072,3.28,.19,.16,2.38,pale,'Pillars')
                if angle:
                    for side in (-1,1):
                        box(side*1.68,yy-.24,.06,1.54,.52,.49,pale,'Props')
                        for i in range(6):bloom(side*1.68-.59+i*.235,yy-.34,.68,.22)
                continue
            if spaced and id=='R3':
                if angle:
                    dx=1.09 if center_sides else 1.54
                    for x in (-dx,dx):
                        window(x,yy,.92,.84,1.34,pale,False,True)
                        window(x,yy,4.32,.78,1.14,beam,True)
                        box(x,yy-.16,5.58,1.17,.23,.11,pale,'Lintels')
                    trail(-width/2+.24,yy-.2,.35,4.82)
                else:
                    window(1.14,yy,.92,.89,1.39,pale,False,True)
                    window(-1.22,yy,4.29,.81,1.18,beam,True)
                continue
            if small:
                # Mirror the approved compact pairs. The front of U4 also has a bay.
                mansion=id=='U4'
                dx=(1.56 if angle else 2.26) if mansion else (width+.94)/6
                for x in (-dx,dx):
                    if angle or mansion or abs(x-entry)>1.39:
                        window(x,yy,1.02,.86 if mansion else .74,1.24 if mansion else 1.09,
                               trim,False,mansion or id=='M4',pane=None if mansion else pane)
                    window(x,yy,4.16,.76 if mansion else .69,1.12 if mansion else 1.01,
                           trim,mansion or not angle or id=='M4',mansion,pane=pane)
                    box(x,yy-.145,5.41 if mansion else 5.26,1.12,.22,.115,trim,'Lintels')
                if not mansion:
                    for x in (-width/2,0,width/2):
                        box(x,yy-.066,3.18,.15,.17,h-3.18,beam,'Beams')
                    for sign in (-1,1):
                        edge=sign*(width/2-.05)
                        rod((edge,yy-.09,5.04),(edge-sign*.69,yy-.09,5.94),.14,beam)
                continue
            if spaced and id=='U5':
                # A continuous entablature wraps both elevations under the pediment.
                if not angle:
                    for z,expand,height,mat in [(5.86,.26,.14,pale),(6,.17,.51,stone),
                                                (6.49,.34,.12,pale),(6.61,.45,.17,pale)]:
                        box(0,0,z,w+expand,d+expand,height,mat,'Eaves')
                    for face,span,wall in ((0,w,y),(-pi/2,d,-a)):
                        with local(rot=face):
                            count=round(span/.45)
                            for i in range(count):
                                box(span*((i+.5)/count-.5),wall-.16,6.17,.175,.21,.31,pale,'Corbels')
                for x in (-width/3,0,width/3):
                    if angle:window(x,yy,.92,.89,1.39,pale,False,True)
                    window(x,yy,4.02,1.0,1.55,pale,True,True)
                    box(x,yy-.16,5.57,.20,.21,.26,pale,'Lintels')
                continue
            n=3 if width>5 and not low else 2
            for i in range(n):
                x=(i-(n-1)/2)*width/n
                if angle or abs(x-entry)>1.39 and id not in ('M3','L1','H1','U5'):
                    window(x,yy,.92,.89,1.39,trim,False,upper or rose,low)
                if h>5 and not (not angle and id in ('R3','R5','U4','M5') and abs(x-(1.14 if id=='R3' else 0))<1.46):
                    window(x,yy,3.8,1,1.55,beam if not upper else pale,rose or upper or market,upper,low or sea,not(low and i==1))
                if market or id in ('L2','H2','H5'):
                    box(x-width/n/2,yy-.07,3.1,.16,.18,h-3.1,beam,'Beams')
    if id in ('R3','R5','M5','U4'):
        bx=1.14 if id=='R3' else 0
        bay(bx,y,3.18,h-3.18,key,m,compact=spaced,pane=pane)
        if id=='R3':balcony(-.89,y,3.41,2.79,iron)
    if rose or upper:
        for x in (a-.39,-a+.39):planter(x,y-.63,0,.98)
        trail(-a-.04,y-.14,.54,4.31,shades if rose else [leaves[2]])
    if id in ('R2','U2','U5'):
        pediment(0,y-.27,h-.02,3.16 if id!='U5' else 4.82)
        if id=='U2':balcony(0,y,3.21,2.37,pale)
        if id=='R2':
            awning(0,y,3.14,w+.45,1.46,red,white)
            bench(-1.11,y-.81)
        if id=='U5':
            for j in range(6):box(0,y-1+j*.151,j*.144,3.9-.11*j,2.01-.30*j,.15,pale,'Stairs')
            for x in (-1.68,1.68):column(x,y-.49,.12,6.91,pale,.28)
    if id in ('U3','R4','H5'):
        arcade(y-1.26,0,w,2.93,3,stone if sea else pale)
        railing(0,y-1.28,3.18,w,pale if not sea else beam,.79,not sea)
        box(0,y-.66,3.04,w,1.39,.18,trim,'Eaves')
        if id=='U3':
            for r,z in ((1.04,0),(.62,.67),(.31,1.14)):
                cyl(0,y-2.67,z,r*.82,.28,stone,r)
                cyl(0,y-2.67,z+.28,r*.91,.04,color('39A9DA'))
            cyl(0,y-2.67,.08,.14,1.58,pale)
        elif id=='R4':
            for x in (-1.55,1.55):cyl(x,y-.66,0,.10,.84,oak);cyl(x,y-.66,.84,.52,.11,oak)
        else:
            with local(-a,0,0,-pi/2):awning(0,0,3.62,d-.3,.65,roofs['azure'][1],drop=1.18)
    if market:
        if id in ('M1','M3','M5'):
            with local(-a,0,0,-pi/2):
                awning(0,0,3.05,d-.13,1.2,red if id=='M1' else cream if id=='M3' else roofs['green'][0],white if id=='M1' else None)
                goods(.13,-.78,d*.62,id=='M3')
        if id=='M3':
            arch(1.69,y-.41,.42,1.27,1.59,stone,.27)
            box(1.69,y-.23,0,1.93,.74,.51,ash,'Props')
            ball(1.69,y-.57,.7,.42,light,.4,.68,'Glow')
        elif id=='M4':
            cyl(1.09,y-1.22,0,.10,2.67,beam)
            cyl(1.09,y-1.22,2.61,1.67,.73,white,.05,8,'Canvas')
            cyl(1.09,y-1.22,.84,.79,.12,oak)
            bench(1.04,y-.51)
        elif id=='M6':
            for x in (-a,a):box(x,y-1.52,0,.19,.19,3,beam)
            roof(0,y-.85,2.85,w+.67,2.43,.67,'rust',.7)
            goods(-.96,y-1.28,2.78)
    if low or sea:
        cargo(-a+.18,y-.69,0,.87,True)
        cargo(-a-.54,.74,0,.84)
        if id in ('H1','L1'):
            awning(0,y,2.92,w*.73,1.01,roofs[key][1])
        if id in ('L2','H2','H3','L5'):
            balcony(.51,y,3.25,w-.98,beam,1.03)
        if id in ('L2','L5'):
            for j in range(4):box(-.91+j*.79,y-1.14,3.24,.59,.056,.78+.09*(j%2),[cream,pink,red,white][j],'Laundry')
        if id=='L5':
            box(.12,-.17,5.75,2.85,d,2.98,wear,'Walls')
            roof(.12,-.17,8.66,3.55,d+.41,.87,'worn')
            window(.21,y-.18,6.49,.94,1.2)
        if id=='H2':
            for j in range(13):
                box(-a+.47,y-3.69+j*.26,.25*j,1.08,.31,.25,oak,'Stairs')
            for x in (-a-.06,-a+.99):rod((x,y-3.71,.89),(x,y-.53,4.04),.13,beam)
        if id=='H3':bench(1.25,y-.62)
    if new:revise(id,w,d,h,key,entry,spaced)


def revise(id,w,d,h,key,entry,spaced=False):
    a,y=w/2,-d/2
    group=id[0]
    if group in 'RU':
        for s in (-1,1):
            for i in range(10):
                box(s*a,y,.41+i*.54,.32,.32,.51,pale if group=='R' else stone,'Ashlar')
        box(0,0,h-.44,w+.26,d+.26,.12,pale,'Eaves')
        lamp(entry+.99,y,2.25,44)
        with local(-a,0,0,-pi/2):
            lamp(.08,0,2.37,21)
            if group=='R':
                for i in range(round(d*4)):bloom(y+.25*i,-.26,3.38+sin(i*.67)*.14,.242)
                if not (spaced and id=='R5'):
                    bench(-1.03,-.52)
                    planter(1.11,-.56,0,.93)
            else:
                box(0,-.52,0,d,.72,.48,stone,'Props')
                for i in range(round(d*2)):bloom(y+.23+.5*i,-.54,.70,.44,[white,leaves[1]])
                cypress(-d*.37,-.63,4.96)
                cypress(d*.36,-.63,3.46)
        if id in ('U3','R4'):
            purple=colors('A356AB C076BA FAB3F9')
            for i in range(14):
                x=-a+i*.195
                for j in range(2+round(sin(i*1.71)*1.5)):bloom(x,y-1.42,3.91-j*.21,.24,purple)
            if id=='U3':
                for j in range(16):
                    q=j*pi/8
                    bloom(1.48*cos(q),y-2.67+1.48*sin(q),.26,.34,[leaves[1]])
                for i in range(6):
                    q=tau*i/6
                    rod((.58*cos(q),y-2.67+.58*sin(q),.34),(.21*cos(q),y-2.67+.21*sin(q),1.25),.069,color('99DEFF'),'Water')
            else:
                for x in (-1.68,1.68):bench(x,y-1.79,0,1.15)
                pediment(0,y-.21,h-.14,3.91)
        if id in ('R3','R5','U4'):
            bx=1.14 if id=='R3' else 0
            for z in (3.4,h-.35):
                cyl(bx,y,z,1.52,.11,pale,n=8,name='Eaves')
            for j in range(11):
                t=pi*j/10
                bloom(bx+1.44*cos(t),y-1.45*sin(t),3.62,.21,shades if group=='R' else [white])
            if id=='R5':
                if spaced:
                    # Rounded crest over the paired bay lights, with an inset brass roundel.
                    arch(0,y-1.44,h-.13,1.30,.69,pale,.16,pink,False)
                    box(0,y-1.5,h-.21,2.39,.30,.15,pale,'Lintels')
                    ball(0,y-1.59,h+.19,.185,gold,.4,1,'Brass')
                else:
                    pediment(0,y-1.44,h-.06,2.47)
                trail(-a+.22,y-.4,1.23,4.2)
            if id=='R3':
                box(bx,y-.35,0,1.71,.78,.56,stone,'Props')
                for j in range(7):bloom(bx-.72+j*.24,y-.45,.79,.27)
            if id=='U4':column(-1.34,y-.69,0,3.23);column(1.34,y-.69,0,3.23)
        if id in ('R2','U2'):
            for s in (-1,1):column(1.12*s,y-.17,3.27,2.82,pale,.103)
            if id=='R2':
                for j in range(15):bloom(-a+.32*j,y-.42,3.43,.197)
                planter(-1.93,y-1.24,0,.83)
            else:
                for s in (-1,1):
                    box(s*2.35,y-.86,0,1.87,.34,.52,pale)
                    box(s*2.35,y-.86,.52,1.87,.48,.36,leaves[2])
                    column(s*1.37,y-.84,0,1.27)
        if id=='U5':
            for s in (-1,1):
                x=2.28*s
                box(x,y-1.32,0,.97,1.36,1.21,pale,'Pillars')
                lion(x,y-1.36,1.21,pale)
                lamp(1.35*s,y-.28,3.11)
    if group=='M':
        for x in (-a,a):box(x,y,0,.18,.21,h,beam,'Beams')
        if id!='M5':
            for s in (-1,1):rod((s*a,y-.11,h),(.49*s,y-.11,h+1.55),.18,beam)
        if id=='M3':
            for j in range(3):
                for i in range(3-j):
                    rod((1.03+i*.38+j*.19,y-.92,.21+j*.31),(1.03+i*.38+j*.19,y-.37,.21+j*.31),.35,oak,'Firewood',9)
            window(0,y,2.96,.81,.82,flowers=True)
            lamp(.89,y-.52,1.87,42)
            chimney(1.44,-.34,h+.21,2.65,stone)
        elif id=='M5':
            awning(-1.91,y,3.17,1.67,1.14,roofs['green'][0])
            cyl(0,y,3.39,1.49,.12,gold,n=8)
            planter(1.95,y-.55,0,.99)
        elif id=='M4':
            trail(a-.19,y-.19,2.44,3.79,[leaves[1]])
            with local(-a,0,0,-pi/2):bench(0,-.76);planter(-1.75,-.53,0,.95)
            for x in (-.03,2.23):cyl(x,y-1.43,0,.29,.48,oak)
            lamp(.47,y,2.14)
        elif id=='M1':
            cargo(a-.12,y-.51,0,.72,True)
            goods(-1.09,y-.61,1.76)
            lamp(1.91,y,2.31)
        elif id=='M6':
            with local(-a,0,0,-pi/2):
                awning(.06,0,3.32,d,.99,roofs['rust'][2])
                goods(.36,-.81,3.72)
            for j in range(7):
                for i in range(3):ball(-1.98+j*.47,y-1.51,2.78-i*.18,.131,[red,gold,leaves[2]][j%3],name='Fruit')
            lamp(1.83,y-1.49,2.1,43)
    if group in 'LH':
        for face,width,yy in ((0,w,y),(-pi/2,d,-a)):
            with local(rot=face):
                n=round(width/.73)
                for j in range(2 if id in ('L1','L3','H1','H3') else 1):
                    for i in range(n):
                        box(width*((i+.5)/n-.5),yy-.08,.04+j*.36,width/n-.033,.21,.33,rng.choice([ash,stone,wear]),'Ashlar')
                if id in ('L2','H2','H5'):
                    box(0,yy-.13,5.63,width,.16,.19,beam,'Beams')
                    for i in range(n+1):box(width*(i/n-.5),yy-.12,3.19,.079,.13,2.91,oak,'Cladding')
        lamp(entry+1.0,y,2.08,42)
        if id=='L1':
            trail(-a,y-.12,.15,3.19,[leaves[1]])
            for x in (-1.35,1.35):box(x,y-.8,0,.16,.15,2.43,beam,'Beams')
        if id=='L3':
            for j in range(9):box(-a,y,.81+.54*j,.43,.43,.49,rng.choice(masonry),'Ashlar')
            bench(1.51,y-.55)
            trail(-a-.14,y+.41,.91,4.51,[leaves[1]])
        if id in ('L2','L5'):
            for x in (-a+1.03,a-.08):
                box(x,y-.94,0,.18,.19,3.19,beam,'Beams')
            window(1.58,y,.88,.86,1.28,shutters=True)
            if id=='L5':
                with local(-a,0,0,-pi/2):
                    balcony(.12,0,3.28,4.09)
                    for i in range(5):box(-1.52+i*.78,-.91,3.44,.55,.09,.75+.11*sin(i),[white,red,pink][i%3],'Laundry')
                    lamp(.01,0,2.28)
        if id in ('H1','H5'):
            with local(-a,0,0,-pi/2):
                for j in range(8):
                    x=-1.85+j*.52
                    for i in range(4):
                        def line(x,i):return x,-.43,3.52-i*.21-.76*cos(x*.85)
                        rod(line(x,i),line(x+.52,i),.052,cream,'Net')
                    rod(line(x,0),line(x,3),.055,cream,'Net')
            for j in range(12):
                def ring(t):return -1.05+.48*cos(t*pi/6),y-1.04,.61+.48*sin(t*pi/6)
                rod(ring(j),ring(j+1),.213,white if j%3 else red,'Buoy',8)
        if id=='H2':
            for j in range(0,13,3):
                box(-a-.06,y-3.69+j*.26,.25*j,.081,.09,.92,beam,'Rails')
            box(-a+.53,y-.46,3.08,1.12,1,.17,oak,'Stairs')
        if id in ('H3','H5'):
            for i in range(3):
                x=-1.38+1.65*i
                for s in (-1,1):
                    rod((x-.78*s,y-1.13,3.32),(x+.78*s,y-1.13,3.99),.106,oak)
            if id=='H3':dormer(.86,y+.39,h+.39,key,blue,1.51)
            else:box(0,y-.75,.01,w+.57,2.5,.18,oak,'Props')


def lion(x,y,z,m):
    ball(x,y,z+.37,.45,m,1.42,.78,'Carving')
    ball(x,y-.34,z+.83,.36,m,1,1.29,'Carving')
    ball(x,y-.64,z+.81,.21,m,name='Carving')
    for s in (-1,1):
        ball(x+.23*s,y-.29,z+1.14,.119,m,name='Carving')
        ball(x+.19*s,y-.62,z+.14,.159,m,1.74,1,'Carving')


def terrace_house(center_sides=False):
    """R4. Inset gable and an open, L-shaped dining loggia on the 6 x 8 lot."""
    width,depth=5.56,7.36
    left,front=-width/2,-depth/2
    x,y=.64,1.10
    w,d=width-2*x,depth-2*y
    face=front+2*y
    # Inset both stories to leave a usable upper terrace and shaded lower walk.
    box(0,0,.02,width+.49,depth+.49,.16,pale,'Stairs')
    box(0,0,.18,width+.28,depth+.28,.08,stone,'Stairs')
    box(x,y,.23,w,d,5.51,pink,'Walls')
    box(x,y,5.56,w+.12,d+.12,.18,pale,'Eaves')
    roof(x,y,5.74,w+.64,d+.61,1.73,'rose',0,True)
    gable(x,face,5.68,w,1.73,d,cream)
    chimney(-1.04,2.31,5.87,1.94,pale)
    window(x,face,3.93,1.19,2.05,beam,False,True)
    arch(x,face-.12,3.85,1.48,2.29,pale,.127,None)
    door(x,face,.35,1.12,2.26)
    for side in (-1,1):
        window(x+side*1.44,face,.88,.68,1.58,beam,False,True)
    with local(left+2*x,y,0,-pi/2):
        window(.11,0,1.04,.81,1.36,beam,False,True)
        if center_sides:
            # Three equal clear spans measured between the outside edges of the frames.
            frame_width=.72+.17
            gap=(d-2*frame_width)/3
            dx=(frame_width+gap)/2
            window(-dx,0,4.05,.72,1.03,beam,True)
            # The extra flower box must not change any subsequent planting.
            plant_state=rng.getstate()
            window(dx,0,4.05,.72,1.03,beam,True)
            rng.setstate(plant_state)
        else:
            window(-.25,0,4.05,.72,1.03,beam,True)
        lamp(1.71,0,2.16,63)
        bench(-1.12,-.39,.26)
    box(0,0,3.43,width+.51,depth+.51,.18,pale,'Eaves')
    box(0,0,3.61,width+.29,depth+.29,.08,stone,'Eaves')
    for u,v,angle,span in ((0,front,0,width),(left,0,-pi/2,depth)):
        with local(u,v,0,angle):
            arcade(0,.26,span,2.95,3)
            railing(0,0,3.69,span,pale,.82,True)
            for i in range(4):
                t=span*(i/3-.5)
                box(t,0,.25,.437,.437,.59,pale,'Pillars')
                box(t,0,3.67,.26,.26,.94,pale,'Pillars')
                box(t,0,4.59,.34,.34,.1,white,'Eaves')
            for side in (-1,1):
                lamp(side*span/3,0,2.63,38)
                rod((side*span/3,-.27,2.99),(side*span/3,-.27,3.42),.042,iron)
    railing(left+x,-front,3.69,2*x,pale,.82,True)
    with local(-left,front+y,0,pi/2):
        railing(0,0,3.69,2*y,pale,.82,True)
    for side in (-1,1):
        u=side*1.54
        v=front+1.08
        cyl(u,v,.26,.095,.79,beam)
        cyl(u,v,1.05,.51,.095,oak)
        cyl(u,v,1.15,.09,.16,pale,.13)
        bloom(u,v,1.37,.15)
        for k in (-1,1):
            with local(u+.72*k,v,.26,-k*pi/2):
                bench(0,0,0,.52)
                box(0,0,.54,.52,.45,.074,red,'Props')
                box(0,.16,.63,.48,.1,.36,red,'Props')
        planter(side*2.83,front-.36,.03,.87)
        planter(x+side*1.15,face-.39,3.69,.67)
    # Wisteria over the open side, pink climbing roses on the far pier.
    purple=colors('8736AA B354C1 C986E9 F0AAFE')
    for i in range(27):
        t=front+.23*i
        bloom(left-.08,t,4.43,.30,[leaves[1],leaves[2]])
        for j in range(2+round(4*(.5+.5*cos(i*1.64)))):
            bloom(left-.27,t,4.34-.204*j,.225-.017*j,purple)
    for i in range(10):
        bloom(left+.19*i,front-.13,4.46-.11*sin(i),.25,purple)
    trail(-2.87,front+.16,.85,3.45,[leaves[2]])
    trail(2.85,front-.11,1.46,2.61)
    for i in range(7):bloom(2.82-.22*i,front-.11,3.77-.22*cos(i*.66),.29)
    planter(left-.38,1.82,.02,.99)


def bakery():
    """M3. Projecting timber shop and a stone oven built into the lower wing."""
    front=-3.05
    x=-1.14
    with local(x,0):
        body(3.38,6.1,3.98,cream)
        gable(0,front,3.93,3.38,1.97,6.1,cream)
        roof(0,0,3.99,3.98,6.82,2.01,'rust',0,True)
        for side in (-1,1):
            box(side*1.63,front-.05,.07,.17,.19,3.92,beam,'Beams')
            box(side*.69,front-.065,3.38,.13,.16,1.74,beam,'Beams')
            rod((side*1.57,front-.13,4.0),(side*.7,front-.13,4.89),.13,beam)
        box(0,front-.085,3.24,3.39,.16,.17,beam,'Beams')
        window(0,front,3.79,.81,1.08,beam,True,True)
        door(.61,front,.15,1.04,2.16,False,beam)
        window(-.83,front,1.22,.81,1.04,beam)
        lamp(-.15,front,2.47,32)
        cargo(-1,front-.48,0,.8,True)
    with local(-2.83,0,0,-pi/2):
        # The dark recess and shelves make the bread legible under the canvas.
        box(.39,-.06,.53,4.32,.14,2.28,dark,'Doors')
        for u in (-2.94,-1.84,.39,2.65):
            box(u,-.11,.07,.16,.17,3.9,beam,'Beams')
        for u in (-.72,1.5):
            window(u,-.11,1.29,1.05,1.01,beam,False,True)
        cloth=color('187477')
        box(.39,-.14,3.23,4.97,.30,.13,beam,'Beams')
        awning(.39,-.24,3.28,4.96,1.18,cloth,drop=.59)
        box(.39,-1.47,2.56,4.95,.024,.044,white,'Canvas')
        for u in (-2,2.78):
            box(u,-1.31,0,.103,.12,2.72,beam,'Beams')
        for u in (-.74,1.52):
            box(u,-.74,0,2.17,.92,.78,oak,'Props')
            for j in range(6):
                box(u-.92+j*.37,-1.21,.06,.345,.052,.72,oak,'Props')
            for z in (.1,.72):
                box(u,-1.25,z,2.21,.094,.1,beam,'Props')
            for j in range(5):
                cx=u-.81+j*.399
                ball(cx,-.81,.94,.198,gold,2.03,1.05,'Bread',10)
                for k in (-1,0,1):
                    rod((cx-.116,-.88+k*.17,1.089),(cx+.116,-.78+k*.17,1.106),.041,white,'Bread')
                ball(cx,-.52,1.16,.19,gold,1.26,.84,'Bread')
    # Lower tiled wing. The flue starts immediately above the oven vault.
    ox=1.54
    box(1.63,.18,0,2.4,5.74,3.32,stone,'Walls')
    gable(1.63,-3.3,3.29,2.4,1.28,6.35,stone)
    box(1.63,-3.26,3.18,2.46,.22,.15,beam,'Beams')
    roof(1.63,.05,3.33,3.07,6.95,1.29,'rust',0,True)
    chimney(ox,-2.26,2.91,3.53,stone)
    for z in (5.72,6.07):
        box(ox,-2.26,z,.6,.65,.095,stone,'Eaves')
    with local(ox,-2.71):
        for j in range(3):
            for i in range(4):
                box((i-1.5)*.62,-.33,.012+j*.317,.608,.68,.306,stone,'Ashlar')
        box(0,-.46,.92,2.67,1.02,.16,pale,'Lintels')
        box(0,-.27,2.94,2.44,.58,.35,stone,'Walls')
        # Recessed soot lining, deep reveal and individual radial voussoirs.
        arch(0,-.043,1.08,1.90,1.85,dark,.15,iron)
        arch(0,-.39,1.08,1.71,1.68,beam,.13,None)
        for i in range(11):
            a,b=i*pi/11+.009,(i+1)*pi/11-.009
            radius=1.25 if i==5 else 1.15
            prism('Lintels',[(r*cos(t),-.74,1.86+r*sin(t)) for r,t in
                             ((.81,a),(.81,b),(radius,b),(radius,a))],
                  (0,.74,0),pale if i==5 else masonry[i%4])
        for sign in (-1,1):
            for j in range(3):
                box(sign*.98,-.37,1.08+j*.26,.34,.74,.248,masonry[(j+1)%4],'Pillars')
        fire=L.mat_basic('Fire',srgb('FF5B0A'),emit=srgb('FF3305'),emit_strength=.82)
        core=L.mat_basic('Heart',srgb('FFB72B'),emit=srgb('FFAB0B'),emit_strength=2.3)
        for i in range(8):
            ball((i-3.5)*.17,-.55,1.15,.095,fire,1.18,.81,'Coals')
        for cx,h,lean in [(-.45,.54,.11),(-.22,.85,-.13),(.02,1.02,.14),(.31,.67,-.11),(.51,.42,.08)]:
            for depth,scale,mat in [(-.48,1,fire),(-.56,.54,core)]:
                vs=[(cx+u*scale,depth,1.17+v*h*scale) for u,v in
                    [(-.18,0),(-.15,.4),(lean-.10,.71),(lean,1),(.12,.51),(.17,.18),(.15,0)]]
                prism('Flame',vs,(0,.06,0),mat)
        import kit
        L.point_light(*(Matrix.Rotation(pi/2,4,'Z') @ (kit.transform @ V((0,-.42,1.25)))+V((*kit.offset,0))),5,(1,.17,.01),.31)
        for j in range(3):
            for i in range(4-j):
                u=.16+i*.29+j*.145
                z=.145+j*.249
                rod((u,-1.39,z),(u,-.72,z),.282,beam,'Firewood',9)
                rod((u,-1.40,z),(u,-1.385,z),.23,oak,'Firewood',9)


def honey_pane():
    return L.mat_basic('Honey glass',srgb('D17C31'),emit=srgb('FFAE4B'),emit_strength=.64)


def lean_tiles(x,y,z,w,depth,drop,key):
    """Single pitched roof with timber underside and independently laid courses."""
    count=max(3,round(w/.37))
    for j in range(4):
        back=y-depth*j/4
        low=z-drop*(j+1)/4
        for i in range(count):
            u=x+w*(i/count-.5)
            v=u+w/count-.012
            prism('Tiles',[(u,back,low+drop/4),(v,back,low+drop/4),
                           (v,back-depth/4-.024,low),(u,back-depth/4-.024,low)],
                  (0,0,-.076),rng.choice(roofs[key]))
    box(x,y-depth,z-drop-.13,w,.115,.115,beam,'Eaves')
    for s in (-1,1):
        u=x+s*(w/2-.14)
        rod((u,y,z-.08),(u,y-depth,z-drop-.08),.145,beam)
        rod((u,y,z-drop-.69),(u,y-depth*.88,z-drop-.06),.11,beam)


def modest_house(id):
    harbour=id=='H1'
    tall=id=='L3'
    W,D=dims[id]
    w,d=W-.32,D-1.12
    a,y=w/2,-d/2
    h=6.12 if tall else 3.83 if harbour else 3.5
    key='harbour' if harbour else 'rust'
    wall=texture('F0D1A5','B5855D') if harbour else wear
    pane=honey_pane()
    body(w,d,h,wall,stone if tall else beam)
    roof(0,0,h,w+.59,d+.61,2.13 if tall else 1.89,key,.72 if tall else 0,not tall)
    chimney(-a+.76,.8,h+.47,1.82,stone)
    # Both visible elevations have weathered stone foundations.
    for angle,width,yy in ((0,w,y),(-pi/2,d,-a)):
        with local(rot=angle):
            n=round(width/.73)
            for j in range(2):
                for i in range(n):
                    box(width*((i+.5)/n-.5),yy-.08,.04+j*.36,width/n-.033,.21,.33,
                        rng.choice([ash,stone,stone,wear]),'Ashlar')
    if tall:
        dormer(.68,y+.73,h+.54,key,wear,.91)
        door(-.91,y,.17,1.15,2.29,True,stone)
        lamp(-1.85,y,2.11,31)
        window(.99,y,1.12,.73,1.03,beam,shutters=True,pane=pane)
        for x in (-.91,.99):
            window(x,y,4.14,.72,1.06,beam,shutters=True,lit=x>0,pane=pane)
            box(x,y-.125,5.31,1.08,.24,.12,stone,'Lintels')
        with local(-a,0,0,-pi/2):
            for z in (1.12,4.14):
                window(0,0,z,.71,1.04,beam,shutters=True,pane=pane)
                box(0,-.13,z+1.15,1.05,.25,.12,stone,'Lintels')
            trail(-1.84,-.22,.19,4.84,[leaves[1]])
            trail(1.81,-.22,2.82,2.74,[leaves[1]])
        for j in range(9):box(-a,y,.81+.54*j,.43,.43,.49,rng.choice(masonry),'Ashlar')
        bench(.99,y-.55,0,1.62)
        planter(-1.89,y-.59,0,.79,[white,leaves[1]])
        return
    gable(0,y,h-.05,w,1.89,d,wall)
    window(0,y,h+.19,.53 if harbour else .38,.68,beam,pane=pane)
    box(0,y-.13,h+.96,.86 if harbour else .68,.24,.11,stone,'Lintels')
    door(0,y,.17,1.08,2.19,False,beam)
    lean_tiles(0,y,3.13 if harbour else 3.0,2.95 if harbour else 2.32,1.0,.38,key)
    if not harbour:
        with local(-a,0,0,-pi/2):
            window(0,0,1.17,.71,.97,beam,shutters=True,pane=pane)
            box(0,-.14,2.28,1.04,.24,.13,stone,'Lintels')
            trail(-1.43,-.18,.29,2.91,[leaves[1]])
            cargo(-1.08,-.51,0,.75,True)
        for s in (-1,1):
            window(s*1.29,y,1.13,.41,.81,beam,pane=pane)
            box(s*.89,y-.84,0,.14,.15,2.58,beam,'Beams')
        planter(-1.39,y-.53,0,.63,[leaves[1]])
        cargo(1.43,y-.55,0,.73,True)
        box(0,y-.56,.015,1.56,.36,.065,stone,'Stairs')
        return
    # The window is forward of the net's low point. Hang a cork line at the eave.
    with local(-a,0,0,-pi/2):
        door(-1.09,0,.17,.91,2.03,False,beam)
        window(.99,0,1.08,.69,.97,beam,shutters=True,pane=pane)
        box(.99,-.14,2.14,.99,.24,.12,stone,'Lintels')
        def net(u,v):
            return u,-.32-.12*cos(.74*u),3.58-.62*cos(.74*u)-v*(.14+.59*cos(.74*u))
        for i in range(14):
            u=-2.10+.3*i
            for k in range(3):
                rod(net(u,k/3),net(u+.3,(k+1)/3),.032,cream,'Net')
                rod(net(u+.3,k/3),net(u,(k+1)/3),.032,cream,'Net')
            for v in (0,1):rod(net(u,v),net(u+.3,v),.048,oak,'Net')
            if i%2==0:ball(*net(u,0),.079,white,name='Corks')
        for u in (-2.1,2.1):rod((u,0,3.62),net(u,0),.09,beam)
    lamp(-.99,y,2.01,34)
    cargo(1.59,y-.54,0,.9,True)
    cargo(1.06,y-.51,0,.57)
    for j in range(16):
        def ring(t):return -1.32+.46*cos(t*pi/8),y-.34,.585+.46*sin(t*pi/8)
        rod(ring(j),ring(j+1),.228,white if j%4 else red,'Buoy',8)


def corner_shop():
    """M5. A diagonal entrance and a turret meeting two street facades."""
    pane=honey_pane()
    a,b=2.84,3.44
    h=6.12
    cut=1.94
    for z,height,ext,mat,name in [(0,h,0,cream,'Walls'),(.02,.42,.065,stone,'Ashlar'),
                                  (3.08,.18,.11,pale,'Eaves'),(h-.24,.26,.12,beam,'Eaves')]:
        u,v=a+ext,b+ext
        prism(name,[(-u,-v+cut,z),(-u+cut,-v,z),(u,-v,z),(u,v,z),(-u,v,z)],(0,0,height),mat)
    roof(0,0,h,6.27,7.49,2.13,'slate',.72)
    dormer(1.05,-b+.69,h+.53,'slate',cream,.84)
    with local(-a+.58,.32,h+.51,-pi/2):dormer(0,0,0,'slate',cream,.84)
    chimney(-1.07,1.97,h+.53,1.62,stone)
    # Begin each awning beyond the entry to leave both lanterns unobstructed.
    for angle,span,wall in [(0,2*a-cut,-b),(-pi/2,2*b-cut,-a)]:
        with local(rot=angle):
            mid=(-1 if angle else 1)*cut/2
            for x in (mid-span/2+.1,mid+span/2-.1):
                box(x,wall-.04,.43,.18,.16,5.48,stone,'Pillars')
            for x in ([mid-.92,mid+.92] if angle else [mid]):
                window(x,wall,4.07,.72,1.09,beam,True,True,pane=pane)
                box(x,wall-.12,5.31,1.06,.22,.11,pale,'Lintels')
            window(mid,wall,1.05,.94,1.14,beam,False,True,pane=pane)
            awning(mid,wall,3.07,span-.51,1.02,roofs['green'][1],drop=.49)
            goods(mid,wall-.60,span-.98)
    with local(-a+cut/2,-b+cut/2,0,-pi/4):
        door(0,0,.17,1.18,2.43,True,pale)
        for side in (-1,1):
            lamp(side*.95,0,2.21,29)
            planter(side*1.12,-.55,0,.70,[white,leaves[1]])
            column(side*1.23,-.09,.09,2.99,pale,.103)
    # Face normals of the 12-sided bay point down the diagonal and 30° either side.
    tx,ty=-a+.66,-b+.66
    cyl(tx,ty,3.06,1.33,3.32,cream,n=12,name='Walls')
    for z,rad,hei,mat in [(2.95,1.23,.15,stone),(3.10,1.48,.21,pale),(3.55,1.41,.11,stone),
                          (5.66,1.43,.14,stone),(6.09,1.52,.23,pale)]:
        cyl(tx,ty,z,rad,hei,mat,n=12,name='Eaves')
    for i in (-1,0,1):
        with local(tx,ty,0,-pi/4+i*pi/6):
            window(0,-1.286,3.99,.51,1.18,beam,False,True,pane=pane)
    cyl(tx,ty,6.32,1.54,1.85,roofs['green'][0],.10,12,'Roof')
    for i in range(12):
        t=i*pi/6
        rod((tx+1.54*cos(t),ty+1.54*sin(t),6.32),(tx+.1*cos(t),ty+.1*sin(t),8.17),
            .067,roofs['harbour'][1],'Ribs',6)
    ball(tx,ty,8.19,.138,gold)


def covered_stall():
    """M6. Two small upper lights per wall and an open, braced fruit stand."""
    a,b=2.84,2.90
    h=6.12
    pane=honey_pane()
    body(2*a,2*b,h,cream)
    roof(0,0,h,2*a+.59,2*b+.61,1.89,'rust',0,True)
    gable(0,-b,h-.05,2*a,1.89,2*b,cream)
    chimney(-a+.76,.8,h+.47,1.82,stone)
    box(0,-b-.07,h,.16,.15,1.76,beam,'Beams')
    for sign in (-1,1):
        rod((sign*.29,-b-.08,h),(sign*1.54,-b-.08,h+.83),.159,beam)
    door(.31,-b,.17,1.13,2.25,False,beam)
    for angle,width,yy in ((0,2*a,-b),(-pi/2,2*b,-a)):
        with local(rot=angle):
            for x in (-width/2,0,width/2):
                box(x,yy-.066,3.18,.16,.17,h-3.18,beam,'Beams')
            dx=(width+.94)/6
            for x in (-dx,dx):
                window(x,yy,4.18,.69,1.01,beam,True,pane=pane)
                box(x,yy-.13,5.31,1.08,.22,.12,beam,'Lintels')
                if angle:window(x,yy,1.11,.7,1.02,beam,pane=pane)
    # Timber posts carry the low roof, retaining space for the display and door.
    roof(0,-b-.81,2.86,2*a+.74,2.58,.65,'rust',.75)
    for s in (-1,1):
        u=s*a
        box(u,-b-1.82,0,.22,.22,2.92,oak,'Beams')
        box(u,-b-1.82,0,.34,.34,.39,stone,'Pillars')
        rod((u,-b-1.82,2.05),(u-s*.79,-b-1.82,2.85),.17,beam)
        rod((u,-b-1.82,2.05),(u,-b-1.02,2.85),.17,beam)
    box(0,-b-1.82,2.79,2*a+.16,.17,.13,beam,'Beams')
    goods(-1.23,-b-1.39,2.59)
    goods(1.87,-b-1.19,1.18)
    lamp(.54,-b-1.52,2.34,28)
    for j in range(3):
        x=-1.85+j*.84
        rod((x,-b-1.71,2.8),(x,-b-1.71,2.48),.05,beam)
        for k in range(3):
            for i in range(3-k):
                ball(x+(i-1+k*.5)*.136,-b-1.74,2.44-k*.163,.108,
                     [shades[0],leaves[3],gold][j],.94,1.3,'Fruit')
    with local(-a,0,0,-pi/2):
        lean_tiles(0,0,3.54,2*b,1.11,.67,'rust')
        goods(.07,-.63,3.61)
        planter(2.36,-.62,0,.83,[white])


def dock_rail(x,y,z,w,n):
    for level in (0,.79):
        box(x,y,z+level,w+.12,.14,.12,beam,'Rails')
    for j in range(n+1):
        u=x+w*(j/n-.5)
        box(u,y,z,.105,.14,.92,oak,'Rails')
        if j==n:break
        for sign in (-1,1):
            rod((u+.05,y,z+.45+.34*sign),(u+w/n-.05,y,z+.45-.34*sign),.098,oak,'Rails')


def dock_stairs(y):
    # The stair ends flush with the gallery. Leave its left end open for access.
    edge=y-1.21
    top=3.27
    left,right=-2.51,.64
    box(1.52,y-.61,top-.17,1.88,1.33,.17,beam,'Stairs')
    dock_rail(1.52,edge,top,1.76,2)
    with local(2.4,y-.6,top,pi/2):
        dock_rail(0,0,0,1.19,1)
    for x in (.64,2.4):
        box(x,edge,0,.17,.17,top,beam,'Beams')
        box(x,edge,0,.29,.29,.32,stone,'Ashlar')
    for j in range(13):
        box(left+(j+.5)*(right-left)/13,y-.71,(j+1)*top/14-.11,.28,1.04,.11,oak,'Stairs')
    for v in (edge,y-.22):
        rod((left,v,.04),(right,v,top-.18),.18,beam,'Stairs')
        rod((left,v,1.01),(right,v,top+.87),.14,oak,'Rails')
        for j in range(5):
            box(left+(right-left)*j/4,v,j*(top-.14)/4,.12,.12,1.03,beam,'Rails')


def harbour_house(id):
    dock=id=='H2'
    villa=id=='H3'
    warehouse=id=='H4'
    pier=id=='H5'
    W,D=dims[id]
    w=W-(1.12 if warehouse else .52)
    d=D-(2.8 if dock else 1.8 if pier else 1.12)
    a,y=w/2,-d/2
    h=5.08 if warehouse else 6.32
    plaster=texture('F0D1A5','B5855D')
    timber=texture('BC8651','76422B','wood',.8)
    pane=honey_pane()
    key='harbour' if warehouse else 'worn' if dock else 'rust'
    rise=2.47 if warehouse else 2.03
    body(w,d,h,oak if warehouse else plaster,stone if villa else beam,3.10)
    roof(0,0,h,w+.6,d+.61,rise,key,.72 if villa else 0,warehouse)
    if warehouse:
        gable(0,y,h-.05,w,rise,d,timber)
    elif not villa:
        with local(-a,0,0,-pi/2):
            gable(0,0,h-.05,d,rise,w,timber)
            box(0,-.08,h,.15,.15,rise,beam,'Beams')
            for s in (-1,1):rod((s*d*.33,-.09,h),(0,-.09,h+rise*.78),.14,beam)
        for x in ([.61] if dock else [-1.52,1.46]):
            dormer(x,y+.69,h+.44,key,timber,1.12 if x>0 else .86)
    if not dock and not warehouse:chimney(-a+.76,.8,h+.47,1.82,stone)
    for angle,width,yy in ((0,w,y),(-pi/2,d,-a)):
        with local(rot=angle):
            n=round(width/.76)
            for j in range(1 if warehouse else 2):
                for i in range(n):
                    box(width*((i+.5)/n-.5),yy-.08,.04+j*.36,width/n-.033,.20,.33,
                        rng.choice([ash,stone,stone,wear]),'Ashlar')
            if not villa:
                z=3.27 if not warehouse else .42
                count=round(width/.255)
                for i in range(count):
                    u=width*((i+.5)/count-.5)
                    box(u,yy-.026,z,width/count-.012,.067,h-z-.16,
                        rng.choice([oak,timber,timber]) if not warehouse or not angle else oak,'Cladding')
                for i in range(3 if warehouse else 4):
                    u=(width-.14)*(i/(2 if warehouse else 3)-.5)
                    box(u,yy-.067,z,.151,.152,h-z,beam,'Beams')
            if not warehouse:
                for s in (-1,1):
                    for j in range(11 if villa else 5):
                        box(s*(width/2-.14),yy-.055,.47+.51*j,.43,.24,.48,rng.choice(masonry),'Ashlar')
    if warehouse:
        warehouse_doors(a,y,pane)
        return
    with local(-a,0,0,-pi/2):
        for x in ([-1.85,1.85] if pier else [0]):
            for z in (1.14,4.23):
                window(x,-.045,z,.69,.97,beam,shutters=villa,pane=pane)
                box(x,-.17,z+1.06,1.01,.22,.11,stone if z<2 or villa else beam,'Lintels')
        if pier:
            # One suspended sailcloth, leaving both rows of windows clear.
            def fold(i,k):
                f=i/32
                sag=sin(pi*f)
                wave=sin(pi*f*10+.6*k)*sag
                return 7.7*(f-.5),-.19-(.22+.16*k)*sag-.092*wave,4.0-(.60+.43*k)*sag-.38*k-.051*wave
            cloth=texture('58758A','354763')
            for j in range(32):
                for mid in (0,.5):
                    prism('Canvas',[fold(j,mid),fold(j+1,mid),fold(j+1,mid+.5),fold(j,mid+.5)],(0,.038,0),cloth)
                rod(fold(j,1),fold(j+1,1),.065,wear,'Ropes')
                rod(fold(j,0),fold(j+1,0),.052,beam,'Ropes')
            for i in (0,32):
                x,v,z=fold(i,0)
                rod((x,0,z),(x,-.27,z),.14,iron,'Ropes')
                ball(x,-.25,z,.086,gold,name='Brass')
        if villa:
            for x in (-1.56,1.44):trail(x,-.19,1.55,3.31,[leaves[1],leaves[2]])
        cargo(-1.33,-.53,0,.87)
        cargo(-.43,-.54,0,.78,True)
    if dock:
        dock_stairs(y)
        for z in (.17,3.31):door(1.43,y,z,.96,2.14,False,beam)
        window(-1.39,y-.055,4.23,.69,.97,pane=pane)
        lamp(2.15,y,2.17,38)
        cargo(-.62,y-.57,0,.79)
        return
    if villa:
        door(-1.25,y,.17,1.22,2.4,True,stone)
        lamp(-.31,y,2.15,32)
        window(1.21,y,1.15,.76,1.05,shutters=True,pane=pane)
        window(-1.25,y,4.22,.7,1.01,flowers=True,shutters=True,pane=pane)
        door(1.21,y,3.32,1,2.08,False,beam)
        bench(1.2,y-.63)
        planter(-2.14,y-.58,0,.73)
        box(0,y-.54,3.1,4.73,1.22,.18,beam,'Eaves')
        dock_rail(0,y-1.09,3.28,4.56,4)
        for s in (-1,1):
            with local(2.28*s,y-.54,3.28,pi/2):dock_rail(0,0,0,1.07,1)
            u=1.2+s*1.04
            box(u,y-1.08,3.27,.14,.14,2.73,beam,'Pillars')
            rod((u,y-1.08,5.97),(1.2,y-1.08,6.74),.13,beam)
        roof(1.2,y+.08,5.97,2.66,2.98,.96,'rust',0,True)
        box(1.2,y-1.1,5.85,2.38,.16,.17,beam,'Beams')
        box(1.2,y-1.1,5.94,.14,.16,.81,beam,'Beams')
        return
    # The pier gallery is carried by three stone arches with an open return.
    box(0,y-.83,.01,w+.64,2.36,.16,oak,'Props')
    arcade(y-1.57,.17,w,2.81,3,cream)
    box(0,y-.83,3.08,w+.44,1.82,.22,beam,'Eaves')
    dock_rail(0,y-1.58,3.30,w,6)
    for s in (-1,1):
        with local(s*a,y-.80,3.30,pi/2):dock_rail(0,0,0,1.56,1)
    for i in range(4):box(w*(i/3-.5),y-1.57,3.29,.17,.18,2.58,beam,'Beams')
    lean_tiles(0,y,6.39,w+.58,1.91,.54,key)
    for x in (-2.14,0,2.14):
        if x:
            window(x,y-.05,4.23,.68,.94,pane=pane)
            window(x,y,1.15,.68,.94,pane=pane)
            lamp(x*.52,y,2.19,42)
        else:
            for z in (.32,3.32):door(0,y,z,1.05,2.15,False,beam)
    cargo(2.72,y-.63,.17,.69,True)
    cargo(-2.81,y-.75,.17,.67)


def warehouse_doors(a,y,pane):
    # The high loading aperture, jib and sheltered side store identify H4.
    for side in (-1,1):
        x=side*1.04
        box(x,y-.08,.10,2.05,.2,3.62,beam,'Doors')
        box(x,y-.201,.27,1.73,.11,3.31,oak,'Doors')
        for z in (.3,1.86,3.46):
            box(x,y-.28,z,1.81,.11,.14,beam,'Doors')
        for z in (.29,3.55):rod((x+side*.88,y-.37,z),(x-side*.84,y-.37,1.92),.21,beam)
        lamp(side*2.44,y-.16,2.76,38)
    window(0,y-.12,4.76,.76,1.01,beam,shutters=True,pane=pane)
    lean_tiles(0,y,4.28,4.45,.75,.32,'worn')
    with local(-a,0,0,-pi/2):
        for x in (-1.68,1.68):window(x,-.06,3.66,.68,.94,pane=pane)
        door(-2.81,-.05,.15,1.09,2.32,False)
        lamp(-1.89,-.06,2.18)
        awning(.93,0,3.16,4.92,1.69,cream,wear)
        for x in (-1.42,3.28):box(x,-1.55,0,.14,.14,2.72,beam,'Beams')
        cargo(2,-.61)
        cargo(.93,-.62,barrel=True)
        cargo(-.91,-.76,0,.81,True)
    box(2.59,y-.15,.05,.22,.27,5.78,beam)
    rod((2.59,y-.15,5.8),(4.5,y-.29,6.85),.27,oak)
    rod((2.59,y-.15,4.45),(3.86,y-.25,6.52),.26,beam)
    rod((4.38,y-.28,6.83),(4.38,y-.28,4.48),.078,iron)
    def hook(j):
        ang=pi*1.63*j/9
        return (4.38+.23*sin(ang),y-.28,4.48+.23*(cos(ang)-1))
    for i in range(9):rod(hook(i),hook(i+1),.115,iron)
    cargo(2.88,y-.57,0,.97,True)
    cargo(-2.99,y-.59,0,.87)
