"""Registered, non-interactive district houses. Test footprints in local metres."""
from kit import *

dims={'R1':(5,6),'U1':(7,9),'M2':(6,8),'L4':(4.5,5.5),'H4':(7,10)}


def body(w,d,h,m,trim=beam,level=3.12):
    box(0,0,.025,w,d,h-.025,m,'Walls')
    box(0,0,.02,w+.12,d+.12,.40,stone,'Walls')
    if h>4.8:
        box(0,0,level,w+.20,d+.20,.16,trim,'Eaves')
    box(0,0,h-.19,w+.20,d+.20,.22,trim,'Eaves')


def build(id,new):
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
                    window(x,yy,4.13,1.03,1.62,flowers=i%2==0)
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
            for x in (-1.84,.01,1.84):window(x,0,.75,1,1.6,beam,False,True)
            lamp(-.97,0,2.37,45)
            cargo(-2.51,-.66,.14,.83,True)
        for s in (-1,1):
            lamp(s*.85,-b+1.23,1.69,56)
            for x in (-2,0,2):box(x+s*.29,-b-.18,4.13,.052,.045,1.62,oak,'Sash')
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
