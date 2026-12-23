"""Approved standalone pilot objects, staged without map placement."""
from kit import *


def build(id,new):
    if id=='street_lamp':
        cyl(0,0,0,.37,.22,iron,.34)
        cyl(0,0,.22,.24,1.02,beam,.14)
        cyl(0,0,1.24,.088,2.38,iron)
        for z in (.24,1.12,3.24):cyl(0,0,z,.16,.09,gold)
        for i in (-1,0,1):
            x=i*.89
            z=4.03-abs(i)*.45
            rod((0,0,2.91),(x,0,z-.39),.104,iron)
            with local(x,.37,z,scale=1.42):lamp(0,0,0,0)
    if id=='flowering_tree':
        petals=colors('CE426C FD739A FF9EB8 FBC5C8')
        rod((0,0,0),(.21,.02,3.61),.65,beam,'Trunk',9,.14)
        for i in range(13):
            t=i*2.39
            r=2.19-i*.105
            x,y=r*cos(t),r*sin(t)
            z=3.38+i*.19
            u=(x*.59,y*.59,z-1.11)
            rod((.11,0,1.41+.12*i),u,.29,oak,'Trunk',8,.087)
            rod(u,(x,y,z),.19,beam,'Trunk',7,.056)
            ball(x,y,z,.99,petals[i%3],1,.81)
            for j in range(11):
                a=j*2.39
                ball(x+.76*cos(a),y+.76*sin(a),z+rng.uniform(-.45,.64),.48,rng.choice(petals))
    if id=='fountain':
        from lots import fountain
        fountain(0,0,2.12)
        cyl(0,0,0,3.01,.31,stone,n=18)
        for t in (-1,1):planter(t*3.13,.14,0,1.37)
