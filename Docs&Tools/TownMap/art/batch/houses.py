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
