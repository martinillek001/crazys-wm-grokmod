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
    if not new:return
    if id=='street_lamp':
        for s in (-1,1):
            for i in range(8):
                def arm(j):
                    q=j*pi/8
                    return s*(.48-.42*cos(q)),.013,3.21-.21*sin(q)
                rod(arm(i),arm(i+1),.093,gold,'Brass',7)
        for k in range(8):
            q=k*pi/4
            rod((.27*cos(q),.27*sin(q),.19),(.17*cos(q),.17*sin(q),1.09),.056,gold,'Brass',7)
        for t in (-1,0,1):
            z=4.03-abs(t)*.45
            cyl(t*.89,0,z+.31,.31,.16,gold,.04,8)
            ball(t*.89,0,z+.63,.087,gold)
    if id=='flowering_tree':
        for i in range(8):
            q=i*tau/8
            rod((.04,0,.51),(.72*cos(q),.72*sin(q),.035),.27,beam,'Trunk',7,.05)
            u=V((1.54*cos(q),1.54*sin(q),2.85+.24*sin(3*q)))
            rod((0,0,1.03),u,.22,beam,'Trunk',7,.083)
            for k in range(3):
                angle=q+.33*(k-1)
                pt=V(((2.99+.43*cos(q*3))*cos(angle),2.39*sin(angle),3.29+.52*cos(3*q)+.22*k))
                rod(u,pt,.14,oak,'Trunk',7,.04)
                for j in range(8):
                    ball(*(pt+V((rng.uniform(-.42,.42),rng.uniform(-.38,.38),rng.uniform(-.31,.32)))),rng.uniform(.19,.42),rng.choice(petals))
        for i in range(95):
            x,y=rng.uniform(-2.87,2.88),rng.uniform(-2.3,2.3)
            ball(x,y,.031,.069,rng.choice(petals),.74,.33)
    if id=='fountain':
        jet=L.mat_basic("Aquamarine",srgb('69CFFF'),emit=srgb('8CCFFF'),emit_strength=1.84)
        for i in range(18):
            q=i*tau/18
            with local(rot=q):
                box(0,-2.83,.21,.92,.19,.56,stone,'Panels')
                ball(0,-2.94,.5,.136,gold,.47,1.14,'Brass')
            if i%2:continue
            for z,r,h in ((2.54,1.71,1.67),(4.08,.88,1.48)):
                def flow(t):
                    rad=r+.71*t
                    return rad*cos(q),rad*sin(q),z+.23*t-h*t*t
                for j in range(7):rod(flow(j/7),flow((j+1)/7),.074,jet,'Water',7)
                ball(*flow(1),.14,jet,1,.52,'Water')
        for z,r in ((.73,2.98),(2.51,1.79),(4.04,.94)):cyl(0,0,z,r,.082,gold,n=24,name='Rim')
        cyl(0,0,4.92,.22,.71,gold,.02)
