"""Lot-specific geometry. World origins and extents come from the frozen lot table."""
from kit import *
from houses import body,lion

royal,plum,wine,sea,green,scarlet,silk,water=colors('163F89 662F86 9C1642 16769F 086455 B41D29 FFF2D5 3087BE')


def dome(x,y,z,r,m,cap=gold):
    cyl(x,y,z,r*1.04,.27,pale,name='Eaves',n=24)
    def p(i,j):
        t=i*pi/16
        return x+r*cos(j)*cos(t),y+r*sin(j)*cos(t),z+.22+r*sin(t)*.88
    for i in range(8):
        cyl(x,y,p(i,0)[2],r*cos(i*pi/16),p(i+1,0)[2]-p(i,0)[2],m,max(.02,r*cos((i+1)*pi/16)),24,'Cupola')
        for j in range(12):rod(p(i,j*pi/6),p(i+1,j*pi/6),.112,cap,'Ribs',6)
    top=z+.21+.88*r
    cyl(x,y,top,.33,.31,cap,.18)
    ball(x,y,top+.41,.22,cap)
    cyl(x,y,top+.47,.17,.51,cap,.02)


def motif(x,y,z,key,s=1,m=gold):
    with local(x,y,z,scale=s):
        def stroke(points,t=.15,mat=m):
            for (a,b),(c,d) in zip(points,points[1:]):rod((a,0,b),(c,0,d),t,mat,'Sigil',8)
        if key=='clinic':
            box(0,0,-.56,.36,.15,1.12,scarlet,'Sigil');box(0,0,-.18,1.12,.15,.36,scarlet,'Sigil')
        elif key=='bank':
            for j in range(3):
                for i in range([2,4,3][j]):cyl((j-1)*.39,0,-.41+.19*i,.23,.15,m)
        elif key=='arena':
            for t in (1,-1):
                stroke([(-t*.5,-.51),(t*.51,.57)],.14)
                stroke([(-t*.53,-.19),(-t*.16,-.52)],.1)
        elif key=='studio':
            for sign in (-1,1):
                u=sign*.29
                ball(u,0,0,.285,m,.45,1.49,'Sigil')
                for t in (-1,1):ball(u+.11*t,-.13,.084,.048,dark)
                rod((u-.105,-.13,-.14),(u,-.14,-.14+.089*sign),.058,dark)
                rod((u+.105,-.13,-.14),(u,-.14,-.14+.089*sign),.058,dark)
        elif key=='centre':
            for sign in (-1,1):ball(sign*.18,0,0,.252,iron,name='Sigil')
            cyl(0,0,.05,.391,.51,iron,.01)
            cyl(0,0,-.46,.24,.41,iron,.03)
        elif key=='shop':
            ball(0,0,-.1,.42,m,.61,.92,'Sigil')
            cyl(0,0,.21,.115,.26,m,.26)
        elif key=='workshop':
            stroke([(-.38,-.55),(.24,.32)],.17)
            stroke([(-.13,.51),(.52,.05)],.32)
        elif key=='prison':
            for t in (-1,1):
                stroke([(t*.24+.21*cos(i*pi/6),t*.24+.21*sin(i*pi/6)) for i in range(13)],.099)
            stroke([(-.24,-.24),(.24,.24)],.092)
        elif key in ('slave_market','4'):
            stroke([(0,-.48),(0,.55)]);stroke([(-.53,.32),(.53,.32)])
            for t in (-1,1):
                u=.39*t
                stroke([(u-.18,-.21),(u,.31),(u+.18,-.21)],.048)
                cyl(u,0,-.3,.04,.16,m,.24)
        elif key=='3':
            for i in range(2):stroke([(-.55+j*.11,.12-i*.28+.18*sin(j*.69)) for j in range(11)],.17)
        elif key=='rose':
            for j in range(6):ball(.31*sin(j*pi/3),0,.31*cos(j*pi/3),.207,m,.55,1,'Sigil')
            ball(0,-.08,0,.245,red);ball(0,-.21,0,.147,m)
        elif key in ('school','2'):
            ball(-.04,0,.32,.196,m)
            stroke([(-.15,.27),(.06,.03),(-.09,-.22),(.19,-.52)],.235)
            stroke([(-.08,.44),(.21,.32),(.32,.08)],.142)
        elif key=='5':
            for t in (-1,1):stroke([(0,-.28),(.42*t,.19),(.46*t,-.09)])
            stroke([(0,-.52),(0,.55)],.19);stroke([(-.26,-.21),(.26,-.21)])
        elif key=='player_house':
            stroke([(-.44,.0),(0,.43),(.44,0)])
            stroke([(-.29,.08),(-.29,-.39),(.29,-.39),(.29,.08)])
        else:
            stroke([(.19,-.46),(.26,-.17),(.02,.12),(-.04,.41),(-.32,.37)],.212)
            stroke([(.11,-.04),(-.09,-.28),(-.32,-.4)])
            stroke([(.04,.04),(-.32,.01),(-.41,.2)])
            stroke([(.17,-.09),(.45,.17),(.36,.52)],.11)


def banner(x,y,z,key,m,s=1):
    with local(x,y,z,scale=s):
        rod((-.99,0,0),(.99,0,0),.125,gold,n=8)
        for a,b in [(0,gold),(.068,m)]:
            v=.75-a
            prism('Cloth',[(-v,-a,-.06-a),(v,-a,-.06-a),(v,-a,-2.18+a),(0,-a,-2.83+a),(-v,-a,-2.18+a)],(0,.05,0),b)
        motif(0,-.17,-1.23,key)


def steps(x,y,w,n=6,m=pale,carpet=None):
    for i in range(n):
        v=.34*(i-n+.5)
        box(x,y+v,.07,w,.366,.17*(i+1),m,'Stairs')
        if carpet:box(x,y+v,.074+.17*(i+1),w*.52,.367,.035,carpet,'Carpet')


def curtains(x,y,z,w,h,m):
    for s in (-1,1):
        for i in range(7):
            a=s*(w*.55-i*w*.08)
            b=s*(w*.55-i*w*.024)
            rod((x+a,y,z+h),(x+b,y-.08,z+h*.31),w*.139,m,'Drapery',7,w*.04)
            rod((x+b,y-.08,z+h*.31),(x+.7*a+.3*b,y,z),w*.083,m,'Drapery',7,w*.055)
        box(x+s*w*.48,y-.19,z+h*.31,w*.22,.19,.16,gold,'Brass')


def bars(x,y,z,w,h):
    arch(x,y,z,w,h,stone,.27,iron)
    for i in range(1,10):
        u=(i/10-.5)*w
        top=h-w/2+math.sqrt((w/2)**2-u**2)
        box(x+u,y-.16,z,.1,.15,top,beam,'Frames')
    for j in range(1,4):box(x,y-.22,z+j*h*.19,w,.14,.133,ash)


def garden(a,y):
    for t in (-1,1):
        cypress(t*a,y+1.12,5.64,.72)
        planter(t*(a-.61),y-.84,.12,1.42)
        planter(t*(a-1.91),y-.87,.11,.93,[white])


def civic(id,new,W,D):
    w,d=W-3.5,D-6.49
    a,y=w/2,-d/2
    clinic=id=='clinic'
    hall=id=='town_hall'
    theatre=id=='studio'
    bank=id=='bank'
    school=id=='school'
    casino=id=='centre'
    key='rust' if clinic else 'violet' if casino or school else 'azure'
    cloth=royal if hall else wine if school or casino else plum
    h=7.02 if clinic else 8.43
    body(w,d,h,pale,pale,4.14)
    roof(0,0,h,w+.6,d+.63,2.1,key,.86)
    if hall or school or casino:
        cyl(0,.33,h-.15,3.54,1.86,pale,n=24,name='Walls')
        dome(0,.33,h+1.51,3.55,cloth if casino else roofs[key][0])
    if clinic:
        box(0,y+.34,.12,5.24,2.32,7.88,pale,'Walls')
        gable(0,y-.82,7.98,5.24,2.31,4.7,pale)
        roof(0,y+1.34,8.03,5.85,5.11,2.57,'rust',0,True)
        box(3.13,1.7,5.7,2.08,2.08,4.26,pale,'Towers')
        roof(3.13,1.7,9.98,2.65,2.65,1.58,'rust',1)
        motif(3.13,.59,9.17,id,1.02)
        motif(0,y-1.0,7.76,id,1.75)
    for side in (-1,1):
        with local(side*a,0,0,side*pi/2):
            for i in (-1,0,1):
                for z in (1,4.72):
                    window(i*d*.306,0,z,1.41,2.56 if not clinic or z<4 else 1.91,pale,False,True)
                if school or casino:column(i*d*.306+d*.153,-.43,.12,h,pale,.24)
            if school:arcade(-1.07,.11,d,3.52,3)
        for z in (1.14,4.46):window(side*(a-1.36),y,z,1.13,2.4,pale,False,True)
        if not clinic:banner(side*(a-1.22),y-.61,7.45,id,cloth,1.22)
    front=y-(1.09 if clinic else .27)
    box(0,front+.16,.12,5.03,.41,5.26 if clinic else h-.35,pale,'Walls')
    steps(0,front-.26,5.13,6,pale,red if theatre or casino or school else None)
    door(0,front-.09,1.11,2.37,3.32,True)
    window(0,front-.1,4.53,2.31,.69 if clinic else 2.45,pale,False,not clinic)
    if theatre or casino:curtains(0,front-.41,1.14,3.02,5.78,red)
    cap=5.28 if clinic else h-.18
    for t in (-1,1):
        for u in (1.87,2.48):
            column(t*u,front-.68,.18,cap-.26,pale,.236)
        lamp(t*1.54,front-.68,3.15,59)
        if bank:
            box(3.24*t,front-1.24,.11,1.41,1.54,1.43,pale,'Pillars')
            with local(3.24*t,front-1.21,1.57,scale=1.5):lion(0,0,0,gold)
    pediment(0,front-.91,cap,5.89,pale)
    if hall:banner(0,front-1.17,h+.62,id,royal,1.27)
    elif not clinic:
        ball(0,front-1,cap+.56,1.17,gold,.17,1,'Medal')
        ball(0,front-1.13,cap+.56,1.07,white if casino else cloth,.14,1,'Medal')
        motif(0,front-1.36,cap+.56,id,1.55)
    garden(a+.64,y)
    if school:
        for i in range(10):trail(-a-1.13,y+i*.51,6.65+.46*sin(i),1.69,colors('CF81C8 A9499F'))
        fountain(-a-.31,y-1.86,1)
    if new:revise_civic(id,w,d,h,front,key,cloth)


def fountain(x,y,s):
    with local(x,y,.11,scale=s):
        for z,r in ((0,1.41),(.84,.84),(1.57,.44)):
            cyl(0,0,z,r*.62,.32,pale,r,n=18)
            cyl(0,0,z+.31,r*.91,.06,water,n=18)
            for i in range(6):
                q=i*pi/3
                if z:rod((r*cos(q),r*sin(q),z+.31),(r*1.25*cos(q),r*1.25*sin(q),z-.44),.069,color('89D9F9'),'Water')
        cyl(0,0,0,.17,2.22,pale)
        ball(0,0,2.23,.164,gold)


def build(id,new,W,D):
    if 'tier' in id:establishment(id,new,W,D)
    elif id in ('town_hall','studio','clinic','bank','school','centre'):civic(id,new,W,D)
    elif id in ('prison','city_gate','arena'):fort(id,new,W,D)
    else:trade(id,new,W,D)
