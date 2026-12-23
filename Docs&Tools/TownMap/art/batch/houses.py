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
