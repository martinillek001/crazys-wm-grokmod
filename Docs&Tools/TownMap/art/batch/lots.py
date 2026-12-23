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
        if key=='coins':
            coin_stacks(0,.067,0,1.06)
        elif key=='purse':
            # Rounded pouch with a flared mouth and dark drawstrings.
            ball(0,.06,-.165,.46,gilt(),.29,.94,'Purse',16)
            cyl(0,.042,.023,.404,.32,gilt(),.132,16,'Purse')
            cyl(0,.04,.328,.128,.277,gilt(),.316,12,'Purse')
            rod((-.196,-.094,.32),(.196,-.094,.32),.077,beam,'Purse',8)
            rod((-.22,-.1,.30),(-.081,-.31,.038),.047,beam,'Purse',8)
        elif key=='clinic':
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


def flag(x,y,z,m):
    cyl(x,y,z,.053,2.1,iron)
    ball(x,y,z+2.14,.11,gold)
    for i in range(6):
        def p(j,u):return x+.27*j,y+.17*sin(j),z+1.94-.04*j+sin(j)*.11-u*(.83-.07*j)
        prism('Cloth',[p(i,0),p(i+1,0),p(i+1,1),p(i,1)],(0,.045,0),m)


def fort(id,new,W,D):
    gate=id=='city_gate'
    if id=='arena':
        r=min(W,D)*.41
        cyl(0,0,.11,r-.59,.29,wear,n=32)
        for i in range(24):
            with local(rot=i*tau/24):
                w=2*r*math.tan(pi/24)
                if i not in (0,1,23):
                    box(0,-r+.56,.12,w+.04,1.14,6.81,pale,'Walls')
                    window(0,-r,.71,1.43,2.94,stone,False,True,False,False)
                else:
                    box(0,-r+.56,4.82,w+.06,1.14,2.14,pale,'Walls')
                for z in (4.38,6.54,10.17):box(0,-r+.42,z,w+.14,1.54,.34,stone,'Eaves')
                arcade(-r+.12,6.84,w,3.04,1)
                if i%4==0:flag(0,-r,10.51,red)
                if i in (0,3,21):banner(0,-r-.58,8.1,id,scarlet,1.35)
                if i in (5,19):awning(0,-r,3.03,w,1.5,scarlet)
        bars(0,-r-.13,.12,4.51,5.75)
        if new:
            for j in range(4):
                for i in range(2,23):
                    with local(rot=i*tau/24):
                        rad=r-1.42-.62*j
                        box(0,-rad,.38,.263*rad,.67,3.31-.78*j,cream if j%2 else stone,'Seating')
            for t in (-1,1):
                box(t*3.06,-r+.11,.13,1.16,1.51,4.95,stone,'Pillars')
                awning(t*5.61,-r+1.3,3.45,2.39,1.79,red)
                brazier(t*3.64,-r-.94)
        return
    a=4.01 if gate else 6.27
    y=-1.43 if gate else -4.95
    m=stone if gate else ash
    h=7.65 if gate else 8.39
    if gate:
        for i in range(22):
            x=(i-10.5)*.24
            base=3.66+math.sqrt(2.64**2-x*x)
            box(x,0,base,.241,2.82,h-base,m,'Masonry')
        arch(0,y,.09,5.24,6.29,pale,.33,None)
        for j in range(-4,5):box(j*.47,y+.29,5.92-.075*j*j,.13,.15,1.65,iron,'Frames')
    else:
        body(12.54,9.9,h,ash,stone,5.28)
        bars(0,y-.06,.13,3.51,4.87)
        banner(0,y-.43,8.88,id,wine,1.15)
        with local(-a,0,0,-pi/2):
            for x in (-2.47,0,2.47):window(x,0,3.38,1.18,2.48,stone,False,True)
    box(0,y+.23,h-.37,a*2,.68,.39,m,'Eaves')
    for j in range(11):box(a*(j/5-1),y+.24,h,a*.11,.69,.78,m,'Towers')
    for s in (-1,1):
        for v in ([0] if gate else [y+.91,-y-.91]):
            x=s*a
            cyl(x,v,.09,1.71,h+1.27,m,n=12,name='Towers')
            for z in (.13,h-.32,h+.98):cyl(x,v,z,1.94,.37,m,n=12)
            if gate:
                banner(x,v-1.82,h-.24,id,royal,1.14)
                for j in range(10):
                    q=j*pi/5
                    box(x+1.64*cos(q),v+1.64*sin(q),h+1.31,.53,.52,.62,pale,'Towers')
            else:
                for j in range(8):
                    q=j*pi/4
                    box(x+1.48*cos(q),v+1.48*sin(q),h+1.29,.21,.21,1.38,beam,'Beams')
                cyl(x,v,h+1.36,.98,1.19,glass)
            top=h+(1.84 if gate else 2.67)
            cyl(x,v,top,2.12,2.29 if gate else 1.31,royal if gate else roofs['slate'][0],.06,12,'Roof')
            if gate:flag(x,v,top+2.26,scarlet)
            if new:
                for k in range(8):cyl(x,v,.75+k*.82,1.75,.075,m if gate else stone)
                for k in (-1,0,1):
                    with local(x,v,0,k*pi/3):window(0,-1.69,2.48,.46,1.41,stone,False,True,False,False)
        if not gate:
            window(3.54*s,y,4.45,1.14,2.43,stone,False,True)
            if new:
                for k in (-1,0,1):box(3.54*s+.23*k,y-.24,4.45,.09,.11,2.38,iron)
                brazier(s*2.83,y-1.3)
        elif new:
            lamp(s*2.91,y-.28,3.23,63)
            column(s*3.02,y-.45,.11,3.66,pale,.21)
    if new and not gate:
        with local(-a,0,0,-pi/2):
            for x in (-2.47,0,2.47):
                for k in (-1,0,1):box(x+.26*k,-.23,3.38,.11,.14,2.33,iron)
            for i in range(-4,5):box(i,0,h,.53,.62,.75,m,'Towers')


def brazier(x,y):
    cyl(x,y,.12,.55,.31,iron)
    cyl(x,y,.42,.29,1,iron,.17)
    cyl(x,y,1.42,.19,.52,iron,.69)
    for j in range(6):ball(x+.19*cos(j),y+.19*sin(j),2.1,.23,light,1,1.4+j*.17,'Glow')


def trade(id,new,W,D):
    if id=='farm':
        with local(2.61,.91,.11):
            body(7.7,9,4.1,red,white)
            roof(0,0,4.16,8.48,9.54,3.54,'wine',0,True)
            gable(0,-4.5,4.1,7.7,3.42,9,red)
            box(0,-4.6,.01,4.15,.22,3.83,wine,'Doors')
            for s in (-1,1):
                box(s*2.15,-4.76,.04,.16,.17,3.89,silk)
                rod((s*2,-4.74,.17),(-s*2,-4.74,3.91),.22,silk)
            window(0,-4.55,4.64,1.43,1.47,white)
            for i in range(13):box(-3.87,-4.11+i*.69,.42,.13,.099,3.52,scarlet,'Siding')
        cyl(-3,4,.1,1.61,7.64,cream,n=18,name='Towers')
        dome(-3,4,7.74,1.73,red,beam)
        for i in range(6):
            for j in range(8):
                x,y=-6.66+i*.94,-8.46+j*.94
                ball(x,y,.41,.42,rng.choice(leaves))
                for k in range(3):ball(x+.18*sin(k*2),y+.18*cos(k*2),.49,.21,leaves[3])
        for i in range(7):
            x=-6.71+i*1.12
            box(x,0,.12,.19,.19,1.39,beam)
            if i<6:box(x+.54,0,.84,1.13,.14,.22,oak)
        for i in range(4):cyl(2.69+i, -5.21,.13,.56,.98,gold)
        return
    if id=='slave_market':
        with local(-3.72,0,.12):
            body(6.11,9.69,5.62,cream,pale)
            roof(0,0,5.64,6.91,10.36,2.13,'rose',.63)
            pediment(0,-5.58,5.52,5.69)
            for t in (-1,1):column(t*2.19,-5.37,0,5.56,pale,.28)
            door(0,-4.87,.29,1.86,3.29)
            banner(0,-5.86,5.58,id,wine,1.03)
            with local(-3.06,0,0,-pi/2):
                for x in (-3,0,3):window(x,0,1.21,1.39,2.73,pale,False,True)
        box(3.47,2,.11,5.35,4.05,1.25,oak,'Walls')
        steps(3.5,0,2.31,7,oak)
        for x in (1.14,5.81):
            for y in (.16,3.86):box(x,y,1.31,.16,.16,3.61,beam)
        roof(3.47,2,4.9,5.88,4.91,1.52,'wine',1)
        for i in range(17):
            for x,y in [(7,-5.52+i*.72),(-.43+i*.46,-5.52)]:
                if y<0 and 1.94<x<4.31:continue
                cyl(x,y,.12,.238,2.4,oak,n=7)
                cyl(x,y,2.52,.238,.48,oak,.016,7)
        cargo(.19,-6.47,.12)
        return
    home=id=='player_house'
    shop=id=='shop'
    w,d=(10,10) if home else (8.97,8.59)
    a,y=w/2,-d/2
    key='rust' if home else 'rose' if shop else 'slate'
    m=pale if home else cream
    h=6.67 if home else 5.51
    body(w,d,h,m,pale if home else beam)
    roof(0,0,h,w+.69,d+.71,2.76,key,.73 if home else 0,not home)
    if not home:
        gable(0,y,h-.05,w,2.61,d,cream)
        window(0,y,5.82,1.18,1.38)
        for x in (-a,-2,2,a):box(x,y-.07,.13,.24,.25,h,beam,'Beams')
    chimney(-2.87,.76,h+.49,2.42,stone)
    with local(-a,0,0,-pi/2):
        for x in (-2.85,0,2.85):
            for z in (1,3.64):window(x,0,z,1.38,1.61,beam,home and z>2,home)
            if not home:box(x+1.4,-.14,.11,.21,.23,h,beam,'Beams')
        if shop:awning(0,0,3.32,d+.34,1.42,red,white);goods(0,-.96,5.37)
    entry=0 if home or shop else 2.61
    door(entry,y,.25,1.61,2.68,home)
    lamp(entry-1.25,y,2.41,44)
    if home:
        bay(-a+.76,y+.36,.13,h,'rust',pale)
        balcony(0,y,3.33,4.13,iron,1.11)
        window(0,y,3.72,1.74,2.39,pale,False,True)
        pediment(0,y-.32,6.57,4.36)
        garden(a,y+1.4)
        for t in (-1,1):
            railing(t*3.63,y-2.37,.13,4.05,iron,1.77)
            for u in (1.62,5.61):column(u*t,y-2.37,.14,2.11,pale,.23)
        banner(2.83,y-.51,6.52,id,royal,1.07)
    else:
        rod((1.68,y-.39,5.29),(4.5,y-.39,5.29),.14,beam)
        banner(3.25,y-.51,5.24,id,wine if shop else beam,1.12)
        if shop:
            for t in (-1,1):
                window(t*2.74,y,.94,2.34,1.83,beam)
                goods(t*2.81,y-.97,2.88)
            awning(0,y,3.44,w+.72,1.48,red,white)
        else:
            arch(-1.47,y-.24,.34,3.49,4.05,stone,.34)
            ball(-1.47,y-.44,1.28,1.13,light,.4,.79,'Glow')
            box(-1.47,y-.63,.1,3.72,1.34,.99,ash,'Props')
            box(-1.87,y-1.69,.13,1.11,.75,1,iron,'Props')
            box(-1.87,y-1.69,1.09,1.96,.79,.34,iron,'Props')
            cargo(3.87,y-.77,.12,.86,True)


def revise_civic(id,w,d,h,front,key,cloth):
    a,y=w/2,-d/2
    for t in (-1,1):
        for j in range(12):
            box(t*a,y,.48+j*(h-.66)/12,.51,.49,(h-.66)/12-.031,pale,'Ashlar')
        with local(t*a,0,0,t*pi/2):
            for j in range(4):
                x=(j-1.5)*d*.306
                column(x,-.29,.19,h-.39,pale,.199)
            box(0,-.52,.11,d,1,.56,stone,'Props')
            for j in range(16):bloom(d*(j/16-.46),-.58,.85,.39,[white,leaves[1]])
            if id in ('town_hall','studio','bank'):
                banner(0,-.72,h-.71,'4' if id=='bank' else id,cloth,1.63)
        if id=='clinic':
            trail(2.84*t,y-.83,.26,6.83,[leaves[1],leaves[2]])
            chimney(t*4.44,1.77,h+.34,2.52,pale)
            dormer(t*4.69,y+.81,h+.53,key,pale,1.38)
        elif id in ('bank','studio','town_hall'):
            x=(a-.31)*t
            column(x,y-.21,.17,h+.56,pale,.32)
            ball(x,y-.21,h+.95,.32,gold)
            if id!='bank':flag(x,y+.21,h+.92,royal if id=='town_hall' else scarlet)
            else:
                for j in (-1,0,1):box(j*.48,front-.32,1.18,.079,.13,3.98,iron)
                motif(t*3.14,y-.69,5.19,'4',1.25)
        if id=='studio':
            lamp(2.75*t,front-1.81,2.51,63)
            cyl(2.75*t,front-2.08,.14,.12,2.31,iron)
            for x in (2.51,4.21):
                u=t*x
                box(u,y+.08,h,.74,.72,.68,pale)
                cyl(u,y+.06,h+.61,.37,.98,white,.16)
                ball(u,y+.06,h+1.79,.215,white)
                rod((u,y,h+1.32),(u+.46*t,y,h+1.92),.151,pale)
    box(0,0,h-.51,w+.48,d+.47,.17,gold,'Eaves')
    if id=='town_hall':
        for i in range(16):
            q=i*pi/8
            cyl(3.47*cos(q),.33+3.47*sin(q),h,.127,1.58,pale)
        for t in (-1,1):column(2.71*t,front-1.89,.16,1.42,pale,.28)
    if id=='clinic':
        box(0,front-.41,4.42,2.47,.15,.13,pale)
        motif(0,front-1.12,5.99,'clinic',.88)


def anchor_framing(w,d,h,tier):
    """EST-HB. Exposed timber uprights and light stone footings above the dock."""
    for angle,width,yy in ((0,w,-d/2),(-pi/2,d,-w/2)):
        with local(rot=angle):
            for side in (-1,1):
                u=side*(width*.152 if angle else 1.73)
                # The Tier III stone arch covers the middle of the upper facade.
                top=3.12 if tier==3 and not angle else h-.18
                box(u,yy-.104,.35,.17,.164,top-.35,beam,'DockFrame')
                box(u,yy-.112,.03,.29,.26,.61,stone,'DockFrame')
                box(u,yy-.114,.64,.32,.28,.109,pale,'DockFrame')
                if tier==2 and not angle:
                    rod((side*1.13,yy-.13,h+.05),(0,yy-.13,h+1.47),.151,beam,'DockFrame')
            if tier==2 and not angle:
                box(0,yy-.12,h,.16,.17,1.81,beam,'DockFrame')


def establishment(id,new,W,D,revised=False,match_awning=False):
    k='rose' if id.startswith('golden') else id.split('_')[1]
    tier=int(id[-1])
    fine=tier==3 or k=='5'
    pier=k=='3'
    poor=k=='2'
    m={'rose':pink,'2':oak,'3':blue if tier>1 else oak,'4':cream,'5':pale}[k]
    if tier==3 and k in ('rose','4'):m=pale
    dock_refit=revised and pier
    compact=dock_refit and tier==2
    if dock_refit:
        # Approved Harbour timber, also on the dormers and arched infill.
        m=texture('BC8651','76422B','wood',.8)
    if compact:
        from houses import honey_pane
        pane=honey_pane()
    else:
        pane=None
    cloth={'rose':wine,'2':red,'3':sea,'4':green,'5':plum}[k]
    key={'rose':'rose' if tier==2 else 'azure','2':'worn' if tier<3 or revised else 'green','3':'worn' if tier==1 else 'harbour','4':'rust' if tier<3 else 'green','5':'violet'}[k]
    trim=pale if fine and not poor or tier==2 and k in ('rose','4') else beam
    w,d=6.18+tier*.69,D-4.9+tier*.39
    a,y=w/2,-d/2
    h=5.56+tier*.49
    deck=.49 if pier else .11
    if pier:
        for i in range(19):box(0,D*((i+.5)/19-.5),.11,W-.03,D/19-.029,.36,oak,'Deck')
        for i in range(6):
            x=(W-.51)*(i/5-.5)
            cyl(x,-D/2+.24,.12,.17,1.04,beam)
            cyl(x,-D/2+.24,.92,.19,.09,cream)
    with local(z=deck):
        body(w,d,h,m,trim)
        if dock_refit:anchor_framing(w,d,h,tier)
        gable_roof=not fine or poor
        roof(0,0,h,w+.72,d+.72,1.93,key,0 if gable_roof else .71,gable_roof)
        if gable_roof:
            gable(0,y,h-.05,w,1.9,d,m)
            for s in (-1,1):
                rod((s*a,y-.14,h),(0,y-.14,h+1.93),.16,beam)
                box(1.13*s,y-.12,h,.16,.17,1.32,beam,'Beams')
        if tier==3 and k=='rose':
            dome(0,0,h+.89,3.54,roofs['azure'][0])
        if tier==3 and pier:
            arch(0,y-.52,4.27,4.38,4.34,pale,.28,m if dock_refit else blue)
        chimney(-a+.97,1.15,h+.48,2.13,stone if fine else ash)
        if k=='5' or tier==3:
            for x in (-2.32,2.32):dormer(x,y+.94,h+.44,key,m,1.16)
        with local(-a,0,0,-pi/2):
            for i in (-1,0,1):
                x=i*d*.304
                for z in (.87,3.87):
                    if compact:
                        window(x,0,z+.19,.88,1.13,beam,pane=pane)
                        continue
                    window(x,0,z,1.31,1.59,beam,tier>=2 and not pier and z>2,fine,False,not(tier==1 and k!='5' and i!=0 and z>1))
                if trim==beam and (not compact or i==-1):box(x-d*.153,-.09,.11,.17,.16,h-.08,beam,'Beams')
            awning(0,0,3.12,d-.19,1.02,cream if tier==1 and not fine else cloth)
            if tier>=2:balcony(0,0,3.32,d-.46,trim,.84)
            if tier==1 and not fine:
                cargo(1.63,-.58,.01,.81,True)
                cargo(-1.83,-.61,.01,.81)
        Z=.71 if tier==3 and k in ('rose','5','4') else .14
        if Z>.3:steps(0,y-.04,3.68,4,pale,cloth)
        door(0,y,Z,1.76,2.45,tier>=2 or fine,trim)
        curtains(0,y-.35,Z,2.01,2.53,cloth if k!='4' else red)
        for t in (-1,1):
            box(t*a,y,.08,.28,.36,h-.04,trim,'Pillars')
            if compact:
                for z in (1.07,4.16):
                    window(t*(a-.94),y,z,.83,1.14,beam,pane=pane)
            else:
                window(t*(a-.94),y,.89,1.14,1.51,beam,False,fine)
                window(t*(a-.94),y,3.97,1.24,1.66,beam,tier>1 and not pier,fine,False,tier>1 or k=='5')
            lamp(t*1.52,y,2.34,47)
            if tier>=2:
                column(t*1.74,y-.68,.03,3.19,trim,.18)
                if not pier:planter(t*(a-.59),y-1.11,0,1.14,[white] if k=='4' else shades)
        if tier>=2:
            balcony(0,y,3.37,w-.32,trim,.87)
            if compact:
                window(0,y,4.15,1.12,1.23,beam,pane=pane)
            else:
                window(0,y,3.9,1.82,1.81,beam,False,True)
        elif not fine:awning(0,y,3.22,3.68,1.21,cream)
        if k=='5' or tier==3 and not pier:pediment(0,y-.72,h-.12,4.32)
        if tier<3 or poor:
            banner(a-.65,y-1.09,5.51,k,cloth,1.11)
        else:
            ball(0,y-.93,6.43,1.15,gold,.19,1,'Medal')
            ball(0,y-1.09,6.43,1.05,cloth,.17,1,'Medal')
            motif(0,y-1.31,6.43,k,1.48)
            for t in (-1,1):column(t*1.74,y-.63,3.34,h-3.5,pale,.17)
        if new:revise_est(k,tier,w,d,h,key,cloth,trim,match_awning)


def improve_trade(id,W,D):
    if id=='farm':
        with local(-5.3,6.12,.1):
            cyl(0,0,0,1.42,5.63,oak,.77)
            cyl(0,0,5.63,1.09,1.28,red,.06)
            for i in range(4):
                t=pi/4+i*pi/2
                def blade(u,r):return r*cos(t)+u*sin(t),-1.11,4.81+r*sin(t)-u*cos(t)
                rod(blade(0,0),blade(0,3.54),.17,beam)
                for u in (-.34,.34):rod(blade(u,1.07),blade(u,3.55),.086,oak)
                for j in range(7):rod(blade(-.34,1.07+j*.41),blade(.34,1.07+j*.41),.111,cream)
        for i in range(11):
            for j in range(9):
                x,y=1.97+i*.53,-9.41+j*.34
                cyl(x,y,.1,.049,rng.uniform(.86,1.31),gold,n=5,name='Wheat')
                ball(x,y,1.25,.126,white,1,2.38,'Wheat')
        for s in (-1,1):
            box(-1.57,-5.61+3.46*s,.12,.17,.17,1.15,oak)
            box(-1.57,-5.61,.62+.24*s,.14,7,.14,oak)
        for z in (1,5.81,7.27):cyl(-3,4,z,1.67,.11,beam)
        return
    if id=='slave_market':
        for t in (-1,1):
            lamp(3.47+2.36*t,.19,4.32,38)
            box(2.98+t*1.35,-5.49,.14,.29,.27,3.49,beam)
        box(3.47,1.71,1.36,1.37,.64,1.11,oak,'Props')
        awning(-5.05,-4.89,3.35,2.33,1.43,red,cream)
        banner(-2.01,-5.47,4.56,'slave_market',wine,.91)
        cargo(6.32,-6.47,.12,1.18,True)
        return
    if id=='player_house':
        railing(0,-7.37,.12,3.19,iron,1.8)
        motif(0,-7.6,1.28,'player_house',1.31)
        window(3.44,-5,.93,1.19,1.58,pale,False,True)
        trail(-3.06,-5.25,.41,5.53,[leaves[1]])
        lamp(1.37,-5.31,2.51)
        flag(3.26,-3.18,7.64,royal)
        for i in range(11):bloom(-5.31,-3.44+.74*i,.56,.45,[white])
        for x in (-5.61,-1.62,1.62,5.61):ball(x,-7.37,2.41,.2,gold)
    if id=='shop':
        for u in (-2.82,2.82):window(u,-4.33,3.69,1.54,1.15,beam,True)
        dormer(-1.85,-2.16,6.36,'rose',cream,1.59)
        with local(-4.52,0,0,-pi/2):
            banner(2.61,-1.54,5.91,'shop',wine,1.29)
            for i in (-1,1):lamp(i*3.94,-1.03,2.21)
        cargo(3.38,-6.1,.13,1.14,True)
        for j in range(6):ball(-3.76+.32*j,-5.68,1.12,.21,[red,gold][j%2])
    if id=='workshop':
        for j in range(5):cyl(-2.43+j*.48,-4.85,1.11,.16,.41+.87*sin(j*.81),gold,.03)
        for j in range(4):
            x=.48+j*.39
            box(x,-4.81,2.39,.128,.16,1.55,stone)
            box(x,-4.84,3.81,.39,.18,.11,gold)
        with local(-4.49,0,0,-pi/2):
            roof(0,-.96,2.72,6.56,2.62,.65,'slate',.42)
            for x in (-2.81,2.81):box(x,-1.76,.11,.21,.23,2.65,beam)
            for j,m in enumerate([wine,plum,gold,sea]):
                rod((-1.02,-1.35,.31+.36*j),(1.05,-1.35,.31+.36*j),.34,m,'Cloth',9)
            cargo(1.89,-1.4,.11,.83,True)
            lamp(-1.93,-1.22,2.01,52)
        chimney(2.83,-1.86,5.68,3.07,ash)


initial_build=build


def build(id,new,W,D,revised=False,signage=False,match_awning=False):
    if revised and id in ("brothel_3_tier_02","brothel_3_tier_03"):
        establishment(id,new,W,D,revised=True)
        return
    if revised and id=="brothel_2_tier_03":
        # EST-LT right. Clear the side lanterns without changing the registered plot.
        with local(.20,0):
            establishment(id,new,W,D,revised=True,match_awning=match_awning)
        return
    if revised and id=="golden_rose_tier_03":
        rose_palace()
        return
    if revised and id=="slave_market":
        with local(rot=-pi/2):
            auction_yard()
        return
    if revised and id=="shop":
        corner_store(signage)
        return
    if revised and id=="player_house":
        residence()
        return
    if revised and id=="bank":
        with local(0,.63):
            bank_hall(W,D,signage)
        return
    if revised and id=="studio":
        # Reserve a paved margin in front of the bottom step and street lamps.
        with local(0,.84):
            theatre_portico(W,D)
        return
    if new and id=='city_gate':
        # The opening at world Y=-100 runs between X=-9 and X=9.
        with local(1,0,0,-pi/2):
            fort(id,True,D,W)
            for s in (-1,1):
                box(7.21*s,0,.1,3.58,2.3,6.11,stone,'Walls')
                for i in range(4):box(s*(5.83+i*.94),0,6.17,.54,2.26,.78,pale,'Towers')
                box(s*7.26,0,5.76,3.45,2.49,.31,pale,'Eaves')
                cypress(s*7.71,-1.84,3.74)
        return
    if new and id=='slave_market':
        with local(rot=-pi/2):
            trade(id,new,D,W)
            improve_trade(id,D,W)
        return
    initial_build(id,new,W,D)
    if not new:return
    if id in ('player_house','farm','workshop','shop'):improve_trade(id,W,D)
    if id=='prison':
        box(0,0,8.4,11.98,9.79,.16,stone,'Roof')
        for j in range(11):box(1.14*(j-5),4.56,8.51,.64,.73,.77,ash)
        for s in (-1,1):
            for j in range(9):box(s*5.96,j-4,8.51,.54,.56,.84,ash)
        roof(.44,1.1,8.6,6.86,4.11,1.35,'slate')
    if id=='arena':
        r=min(W,D)*.41
        for i in range(24):
            with local(rot=i*tau/24):
                box(0,-r+.31,9.82,2.43,1.34,.39,pale,'Eaves')
                if i%3==0:banner(0,-r-.28,9.73,id,wine,1.2)
                if i in (0,1,23):box(0,-r+.63,5.65,2.34,1.21,.95,stone,'Walls')
    if id=='school':
        for t in (-1,1):
            x=3.12*t
            box(x,-6.14,.11,.89,1.07,.93,pale,'Pillars')
            cyl(x,-6.14,1.03,.41,1.19,white,.16)
            ball(x,-6.14,2.35,.191,pale)
            banner(x,-5.75,6.63,id,wine,.96)
        with local(-5.24,0,0,-pi/2):
            arcade(-1.1,4.22,9.54,3.68,3)
            for j in range(16):bloom(-4.21+j*.54,-1.14,8.14,.57,[plum,pink_petals,white])
    if id=='centre':
        with local(-6.51,0,0,-pi/2):
            arcade(-.93,.11,12.41,3.76,4)
            for i in (-1,1):
                curtains(i*3.68,-.95,4.13,2.19,3.84,red)
                lamp(i*1.52,-1.11,2.87,57)
            banner(0,-1.34,7.94,'centre',white,1.75)
        for s in (-1,1):
            x=1.87*s
            box(x,-7.47,8.14,1.38,.71,1.42,scarlet,'Props')
            for i in (-1,1):
                for j in (-1,1):ball(x+.32*i,-7.85,8.86+.33*j,.119,white)
            dome(5.36*s,-4.86,8.43,1.39,wine)


pink_petals=color('EC88CE')


def revise_est(k,tier,w,d,h,key,cloth,trim,match_awning=False):
    a,y=w/2,-d/2
    fine=k in ('rose','4','5')
    if tier==1:
        window(0,y,3.8,1.28,1.48,beam,False,k=='5',True,k!='2')
        if k!='5':
            for j in range(10):
                x=-a+.36+j*.67
                box(x,y-.07,.05,.631,.24,.42,ash if j%3 else stone,'Ashlar')
            for t in (-1,1):
                rod((t*a,y-.11,3.19),(t*(a-1),y-.11,4.14),.21,beam)
        if k in ('2','3'):
            for j in range(11):
                x=-a-.14+j*.61
                f=y-1.11+rng.uniform(-.31,.1)
                prism('Patches',[(x,y+.05,3.41),(x+.6,y+.05,3.41),(x+.6,f,2.77),(x,f,2.77)],(0,0,-.055),rng.choice([wear,ash,oak]))
            for i in range(9):
                x=-a-.52
                v=-d/2+i*.74
                prism('Patches',[(x,v,h+.04),(x,v+.71,h+.04),(x+2.01,v+.72,h+1.11),(x+2.01,v,h+1.11)],(0,0,-.14),rng.choice([ash,oak,wear]))
    if k=='2':
        if tier==1:
            for i in range(9):box(-a-.81,1.23+i*.36,.02,.15,.33,1.96+rng.random()*.56,oak,'Fence')
            cargo(2.61,y-.68,.03,.87,True)
        else:
            trail(-a-.35,y-.32,.11,5.51,[leaves[1]])
            with local(-a,0,0,-pi/2):
                awning(0,0,5.96,d+.25,.79,plum if tier==2 or match_awning else green)
                for i in (-1,0,1):lamp(i*2.85,-.86,3.89,36)
            awning(-.41,y,6.14,4.84,1.14,wine)
            if tier==3:
                pediment(0,y-1.04,3.16,3.42)
                dormer(.34,y+.12,h+.12,key,oak,1.65)
                for j in range(4):lamp(-3.64+1.52*j,y-1.32,5.09+.13*sin(j),26)
    if k=='3':
        for j in range(7):
            x=-4.89
            v=-d/2+j*d/6
            cyl(x,v,-.26,.137,1.01,beam)
            if j<6:
                rod((x,v,.58),(x,v+d/12,.29),.076,cream,'Rope')
                rod((x,v+d/12,.29),(x,v+d/6,.58),.076,cream,'Rope')
        cargo(-a+.62,y-1.17,.01,.96,True)
        cargo(2.93,y-1.06,0,.92)
        if tier==2:
            for j in range(12):
                def ring(t):return -a-.96,-1.03+.49*cos(t*pi/6),3.83+.49*sin(t*pi/6)
                rod(ring(j),ring(j+1),.213,white if j%3 else red,'Buoy',8)
        if tier==3:
            for t in (-1,1):
                lamp(2.32*t,y-.74,2.49,49)
                column(2.61*t,y-.68,.05,h+.27,pale,.23)
            dome(0,y+.87,h+.23,1.81,sea)
    if k in ('rose','5') or k=='4' and tier>=2:
        palette=shades if k=='rose' else [white] if k=='4' else colors('CA74D2 ECA0EE E4CCF6')
        for s in (-1,1):
            if k=='5':cypress(s*(a+.41),y+.24,3.19,.41)
            planter(2.22*s,y-1.05,0,.93,palette)
        trail(-a-.27,y-.32,.08,4.88,palette if k=='rose' else [leaves[1]])
        with local(-a,0,0,-pi/2):
            box(0,-.46,.06,d-.22,.68,.44,pale,'Props')
            for i in range(round(d*2)):
                x=y+.24+i*.5
                bloom(x,-.51,.71,.37,palette)
                if tier>=2:bloom(x,-.96,4.07+.14*sin(i),.31,palette)
            lamp(d*.43,-.62,2.6,43)
            if tier==3:banner(.01,-1.03,6.71,k,cloth,1.12)
        if tier>=2:
            for j in range(14):bloom(-a+.46+j*(w-.92)/13,y-.96,4.19+.07*sin(j),.25,palette)
            for s in (-1,1):
                arch(1.69*s,y-.79,.18,2.73,2.96,pale,.15,None,False)
            if tier==2:dormer(0,y+.83,h+.48,key,pale,1.34)
        if tier==3:
            for s in (-1,1):
                column(s*(a-.04),y-.29,.06,h+.61,pale,.23)
                ball(s*(a-.04),y-.29,h+.87,.183,gold)
                if k=='rose':
                    x=1.99*s
                    box(x,y-1.69,0,.71,.69,.97,pale,'Pillars')
                    ball(x,y-1.71,1.21,.34,white,1.09,.67,'Carving')
                    rod((x,y-1.69,1.28),(x+.12*s,y-1.69,1.84),.41,pale,'Carving',9,.129)
                    ball(x+.12*s,y-1.69,1.96,.183,pale,name='Carving')
            if k=='5':
                for s in (-1,1):banner(s*3.31,y-1.11,6.86,k,plum,1.19)
            if k=='4':arch(0,y-1.01,1.16,3.17,2.82,pale,.164,None,False)
    if k=='4' and tier==1:
        cargo(-2.66,y-.88,.03,1.07,True)
        cargo(2.54,y-.87,.02,.98)
        with local(-a,0,0,-pi/2):banner(2.01,-1.11,4.71,k,green,.88)
    if tier==2:
        with local(-a,0,0,-pi/2):
            for x in (-d*.4,d*.4):column(x,-.71,0,3.17,trim,.157)
    if fine or tier>1:lamp(-1.27,y-.73,2.16,56)


def theatre_standard(x,y):
    # A rectangular performer banner under an arched, gilded headpiece.
    with local(x,y,0):
        arch(0,0,1.52,2.27,5.91,pale,.18,dark)
        box(0,-.17,1.59,2.05,.11,4.52,gold,'Cloth')
        box(0,-.24,1.72,1.86,.06,4.29,plum,'Cloth')
        for u in (-.87,-.44,0,.44,.87):
            cyl(u,-.19,1.34,.04,.28,gold,.12)
        rod((-1.25,-.27,6.11),(1.25,-.27,6.11),.112,gold)
        for t in (-1,1):
            rod((0,-.15,7.21),(.95*t,-.15,6.12),.084,gold)
            rod((0,-.16,6.15),(.39*t,-.16,6.59),.075,gold)
        ball(0,-.16,7.16,.145,gold)
        ball(.04,-.31,4.93,.18,gold,.48,1.21,'Sigil')
        prism('Sigil',[(-.22,-.32,4.63),(.25,-.32,4.63),(.14,-.32,4.12),(.45,-.32,3.54),
                       (-.43,-.32,3.34),(-.13,-.32,4.15)],(0,.06,0),gold)
        for path in [[(-.15,4.54),(-.56,4.82),(-.24,5.42)],[(.21,4.54),(.63,4.21),(.68,4.85)],
                     [(-.14,3.46),(-.22,2.62),(-.41,2.49)],[(.14,3.45),(.33,2.58),(.5,2.52)]]:
            for (u,z),(v,h) in zip(path,path[1:]):rod((u,-.32,z),(v,-.32,h),.135,gold,'Sigil',8)


def theatre_masks(y):
    # Separately tilted comedy and tragedy emblems above the stage curtains.
    for sign in (-1,1):
        def p(u,v,d=0):
            return .68*sign+u+.21*v*sign,y-d,8.35+v-.21*u*sign
        shape=[(-.61,.78),(0,.64),(.61,.78),(.53,-.23),(.32,-.64),(0,-.79),(-.32,-.64),(-.53,-.23)]
        prism('Sigil',[p(u,v) for u,v in shape],(0,.12,0),gold)
        for (u,v),(x,z) in zip(shape,shape[1:]+shape[:1]):
            rod(p(u,v,.02),p(x,z,.02),.066,white,'Sigil',6)
        for t in (-1,1):
            prism('Sigil',[p(.24*t+u,v,.04) for u,v in
                           [(-.17,.23),(.01,.31),(.17,.18),(-.02,.08)]],(0,.04,0),dark)
        for i in range(-3,3):
            def lip(j):return p(j*.099,-.286+sign*(.106-.024*j*j),.052)
            rod(lip(i),lip(i+1),.115,dark,'Sigil',8)


def theatre_portico(W,D):
    from houses import honey_pane
    w,d=W-3.5,D-6.49
    a,y,h=w/2,-d/2,8.43
    front=y-1.42
    body(w,d,h,pale,pale,4.14)
    roof(0,0,h,w+.6,d+.63,2.1,'slate',.86)
    for z,b,t,m in [(7.52,.46,.21,cream),(7.81,.69,.1,gold),(7.93,.84,.38,pale)]:
        box(0,0,z,w+b,d+b,t,m,'Eaves')
    for s in (-1,1):
        with local(s*a,0,0,s*pi/2):
            for x in (-5.61,-2,2,5.61):
                box(x,-.11,.16,.53,.42,7.48,cream,'Pillars')
                for z in (.14,7.21):box(x,-.14,z,.84,.63,.36,pale,'Pillars')
            for z in (1.29,4.72):
                window(3.76*s*-1,0,z,.92,1.87,pale,rounded=True,pane=honey_pane())
            theatre_standard(0,-.16)
            box(0,-.52,.11,d,1,.56,stone,'Props')
            for j in range(16):bloom(d*(j/16-.46),-.58,.85,.39,[white,leaves[1]])
            cypress(3.71*s,-.69,5.71,.69)
        x=s*(a-.29)
        box(x,y-.07,.14,.67,.67,h+.25,pale,'Pillars')
        cyl(x,y-.08,h+.26,.33,.79,gold,.03)
        flag(x,y+1.47,h+.18,scarlet)
        theatre_standard(4.79*s,y-.12)
        planter(s*4.86,y-1.11,.12,1.53)
        planter(s*5.96,y-1.31,.12,.78,[white])
    box(0,front+.76,.09,6.54,1.56,7.24,pale,'Walls')
    steps(0,front-.22,5.35,6,pale,red)
    door(0,front-.08,1.11,2.55,3.28,False)
    arch(0,front-.11,4.43,2.55,2.48,beam,.09,glass)
    for x in (-.65,0,.65):box(x,front-.22,4.42,.09,.11,2.31,beam)
    curtains(0,front-.4,1.11,3.31,5.79,red)
    for i in (-1,0,1):ball(i*1.12,front-.53,6.91,.73,wine,.44,.59,'Drapery')
    for s in (-1,1):
        for u in (2.24,3.04):
            column(s*u,front-.51,.13,7.03,pale,.274)
            cyl(s*u,front-.51,6.59,.31,.32,gold,.43)
        x=s*2.83
        cyl(x,front-2.04,.12,.29,.43,iron,.15)
        cyl(x,front-2.04,.54,.105,1.83,iron)
        with local(x,front-1.63,2.74,scale=1.54):lamp(0,0,0,88)
    box(0,front-.43,7.07,6.96,1.05,.29,pale,'Lintels')
    gable(0,front-.8,7.34,6.94,3.21,1.86,cream)
    arch(0,front-.87,7.33,4.5,2.35,gold,.14,wine,False)
    theatre_masks(front-1.11)
    for s in (-1,1):
        rod((s*3.67,front-.98,7.37),(0,front-.98,10.66),.28,pale,'Lintels')
        rod((s*3.51,front-1.03,7.28),(0,front-1.03,10.38),.09,gold,'Brass')
    for s in (-1,0,1):
        x,z=3.33*s,8.39 if s else 10.49
        box(x,y-.58,z,.73,.77,.39,pale,'Pillars')
        cyl(x,y-.58,z+.36,.36,.91,white,.16)
        ball(x,y-.58,z+1.49,.21,white,name='Figures')
        for t in (-1,1):
            rod((x,y-.58,z+1.16),(x+t*.53,y-.58,z+(1.77 if s!=1 else .78)),.14,white,'Figures')


def gilt():
    # Keep the struck faces bright even under the deep projecting eaves.
    return L.mat_basic("BurnishedGold",srgb('FFCB30'),emit=srgb('FFB512'),emit_strength=.82)


def coin_stacks(x,y,z,scale):
    """Joined rims in shallow relief with a single exposed face atop each stack."""
    edge=L.mat_basic("CoinEdge",srgb('FFAB09'),emit=srgb('FF9900'),emit_strength=.57)
    with local(x,y,z,scale=scale):
        for u,count in ((-.29,3),(.29,5)):
            curve=[(u-.265*cos(j*pi/10),-.086*sin(j*pi/10)) for j in range(11)]
            for i in range(count):
                v=-.41+i*.183
                rim=[(x,0,v+h) for x,h in curve]+[(x,0,v+.15+h) for x,h in reversed(curve)]
                prism('CoinStacks',rim,(0,.048,0),edge)
            top=[(u+.268*cos(tau*j/24),-.01,v+.16+.095*sin(tau*j/24)) for j in range(24)]
            prism('CoinStacks',top,(0,.054,0),gilt())


def bank_portal(front):
    door(0,front-.12,.94,2.51,2.65,False)
    for k in (-1,1):
        box(.17*k,front-.47,1.81,.085,.09,.65,gilt(),'Brass')
        for z in (1.81,2.46):
            ball(.17*k,front-.48,z,.088,gold,name='Brass')
        for z in (1.28,3.21):
            box(1.05*k,front-.43,z,.39,.088,.096,gold,'Brass')
    # Break the vertical mullion lines with a light stone entablature.
    for z,w,d,h,m in [(3.62,2.84,.62,.14,gold),(3.76,2.86,.49,.42,pale),
                      (4.18,3.03,.61,.09,gold),(4.27,3.12,.73,.19,pale)]:
        box(0,front-.23,z,w,d,h,m,'DoorLintel')
    arch(0,front-.17,4.68,2.06,2.24,beam,.14,glass)
    box(0,front-.305,4.59,2.41,.29,.12,cream,'Lintels')
    box(0,front-.30,5.84,2.09,.08,.105,beam)
    for u in (-.39,.39):
        box(u,front-.3,4.68,.083,.086,1.2,beam)
    for i in range(1,6):
        ang=i*pi/6
        rod((0,front-.31,5.89),(1.04*cos(ang),front-.31,5.89+1.04*sin(ang)),.083,beam)


def purse_standard():
    # Stand off from the return awning, with a braced post tied into the eaves.
    with local(2.16,-1.96,6.16):
        box(0,1.31,-2.16,.19,.22,2.33,beam,'SignBracket')
        box(0,.71,-.06,.165,1.63,.151,beam,'SignBracket')
        rod((0,1.31,-1.18),(0,.14,-.05),.129,gold,'SignBracket',8)
        ball(0,1.31,.19,.142,gold,name='SignBracket')
        banner(0,0,0,'purse',color('701238'),1.47)


def bank_hall(W,D,signage):
    from houses import honey_pane
    # LOT-A r2c2. The paired standards leave the centre clear for the fanlight.
    w,d=W-3.66,D-5.72
    a,y,h=w/2,-d/2,8.34
    front=y-.82
    body(w,d,h,pale,pale,4.08)
    roof(0,0,h,w+.63,d+.64,2.14,'slate',.88)
    for z,b,t,m in [(7.61,.39,.2,cream),(7.84,.56,.11,gold),(7.96,.79,.33,pale)]:
        box(0,0,z,w+b,d+b,t,m,'Eaves')
    box(0,front+.42,.12,6.12,.97,7.83,pale,'Walls')
    steps(0,front-.18,5.24,5,pale)
    if signage:
        bank_portal(front)
    else:
        door(0,front-.12,.94,2.53,3.04,False)
        arch(0,front-.17,4.08,2.59,3.01,beam,.14,glass)
        for i in range(-2,3):
            x=i*.49
            box(x,front-.42,1.04,.071,.085,2.81,iron)
            box(x,front-.26,4.1,.07,.07,1.72,beam)
        for z in (2.34,3.65,5.73):box(0,front-.43,z,2.57,.087,.11,beam)
        for i in range(1,6):
            ang=i*pi/6
            rod((0,front-.34,5.77),(1.29*cos(ang),front-.34,5.77+1.29*sin(ang)),.079,beam)
    symbol,cloth=('coins',color('491665')) if signage else ('4',plum)
    for s in (-1,1):
        with local(s*a,0,0,s*pi/2):
            for x in (-3.81,0,3.81):
                box(x,-.1,.12,.48,.41,7.62,cream,'Pillars')
                for z in (.12,7.25):box(x,-.14,z,.73,.6,.36,pale,'Pillars')
            for z in (1.24,4.74):
                window(-1.91*s,0,z,.85,1.81,pale,rounded=True,pane=honey_pane())
            banner(1.91*s,-.37,7.12,symbol,cloth,1.71)
            box(0,-.51,.12,d,1,.46,stone,'Props')
            for j in range(14):bloom(d*(j/14-.46),-.59,.68,.33,[white,leaves[1]])
        for u in (1.76,2.73):
            column(s*u,front-.32,.17,7.39,pale,.28)
            cyl(s*u,front-.32,7.02,.29,.27,gold,.4)
        banner(4.09*s,y-.49,7.24,symbol,cloth,1.57)
        x=3.46*s
        box(x,front-1.07,.11,1.56,1.49,1.31,stone,'Pillars')
        for z in (.12,1.33):box(x,front-1.07,z,1.77,1.63,.19,pale,'Pillars')
        box(x,front-1.83,.48,.97,.09,.63,pale,'Carving')
        with local(x,front-.57,1.52,scale=1.46):
            lion(0,0,0,gold)
            for k in (-1,1):
                ball(k*.17,-.667,.992,.048,dark,name='Carving')
                cyl(.21*k,-.48,.13,.109,.53,gold)
            ball(0,-.85,.851,.067,beam,name='Carving')
        planter(5.09*s,y-.76,.11,1.04,[leaves[1]])
        for u in (a-.21,2.71):
            box(s*u,y-.08,.13,.48,.54,8.46,pale,'Pillars')
            cyl(s*u,y-.08,8.58,.24,.68,gold,.015)
    box(0,front-.32,7.55,6.39,.93,.49,pale,'Lintels')
    gable(0,front-.61,8.01,6.48,2.31,2.13,cream)
    for s in (-1,1):
        rod((s*3.43,front-.75,7.98),(0,front-.75,10.41),.24,pale,'Lintels')
    if signage:
        rod((0,front-.67,8.85),(0,front-.96,8.85),2.72,gilt(),'Medal',40)
        rod((0,front-.95,8.85),(0,front-1.0,8.85),2.44,cloth,'Medal',40)
        coin_stacks(0,front-1.04,8.85,1.61)
    else:
        ball(0,front-.91,8.56,1.08,gold,.17,.89,'Medal')
        ball(0,front-1.04,8.56,.94,plum,.15,.86,'Medal')
        motif(0,front-1.32,8.56,'bank',1.14)
    cyl(0,front-.72,10.3,.16,.51,gold,.03)


def residence():
    """LOT-B r1c2, offset turret, two stacked openings and a gated forecourt."""
    from houses import honey_pane
    pane=honey_pane()
    w,d,h=8.36,8.52,6.81
    y=-3.48
    with local(.67,.78):
        body(w,d,h,pale,cream,3.28)
        roof(0,0,h,w+.67,d+.7,2.52,'rust',.78)
        chimney(-2.39,-1.45,h+1.16,2.23,pale)
        with local(-w/2,0,0,-pi/2):
            for z in (1.19,4.52):window(-1.06,0,z,.81,1.34,pale,rounded=True,pane=pane)
            trail(.32,-.21,.28,4.62,[leaves[1]])
    x=.96
    box(x,y-.32,.11,3.62,.92,6.9,cream,'Walls')
    gable(x,y-.8,6.9,3.65,1.97,2.95,pale)
    roof(x,y+.54,6.96,4.26,3.55,2.18,'rust',0,True)
    for s in (-1,1):
        rod((x+1.98*s,y-.95,6.91),(x,y-.95,8.98),.22,pale,'Lintels')
        box(x+s*1.6,y-.82,.13,.32,.38,6.79,pale,'Pillars')
        u=x+s*2.7
        window(u,y,4.56,.76,1.26,beam,flowers=True,pane=pane)
        window(u,y,1.24,.76,1.21,pale,rounded=True,pane=pane)
        trail(u+.53*s,y-.37,.24,4.32,[leaves[1],leaves[3]])
        lamp(x+s*1.31,y-.89,2.36,48)
    ball(x,y-.84,7.63,.285,gold,.42,1,'Medal')
    ball(x,y-.92,7.63,.19,beam,.42,1,'Medal')
    ball(x,y-.99,9.23,.154,gold,name='Brass')
    door(x,y-.81,.32,1.68,2.72,True,pale)
    arch(x,y-.94,.29,2.04,2.98,pale,.17,None)
    window(x,y-.84,3.87,1.21,2.25,pale,rounded=True,pane=pane)
    box(x,y-1.22,3.33,3.62,1.32,.27,pale,'Eaves')
    railing(x,y-1.8,3.6,3.44,iron,.91,True)
    for s in (-1,1):
        with local(x+s*1.72,y-1.31,3.6,pi/2):railing(0,0,0,1.01,iron,.91)
        ball(x+s*1.72,y-1.8,4.58,.098,gold,name='Brass')
    with local(-3.74,-2.67):
        for z,rise,radius in ((.12,3.02,1.99),(3.25,3.47,1.68)):
            cyl(0,0,z,radius,rise,pale,n=8,name='Walls')
            cyl(0,0,z+rise-.18,radius+.09,.21,cream,n=8,name='Eaves')
            for i in (-2,-1,0):
                with local(rot=(i+.5)*pi/4):
                    window(0,-radius*cos(pi/8),z+1.01,.71,1.35,pale,rounded=True,pane=pane)
            for i in range(6):
                f=i/6
                r=radius+.21
                tip=1.57 if z<1 else .08
                height=.84 if z<1 else 2.03
                cyl(0,0,z+rise+height*f,r+(tip-r)*f,height/6+.025,
                    roofs['rust'][(i+2)%5],r+(tip-r)*(i+1)/6,8,'Roof')
        ball(0,0,8.89,.16,gold,name='Brass')
    for s in (-1,1):
        cypress(5.89*s,-.41,6.64,.77)
        cypress(5.72*s,2.41,4.73,.65)
        for j in range(10):bloom(5.57*s,-4.82+j*.91,.72,.56,[leaves[1],white])
    # Iron pickets follow the gate arch with the shield facing the street.
    front=-7.31
    for s in (-1,1):
        left,right=sorted([x+s*1.57,s*5.96])
        u=(left+right)/2
        box(u,front,.12,right-left,.4,.57,cream,'Fence')
        railing(u,front,.67,right-left,iron,1.09,True)
        for j in range(7):bloom(left+(right-left)*(j+.5)/7,front+.73,1.08,.38,[leaves[1]])
        for i in (left,right):
            box(i,front,.12,.58,.58,2.04,pale,'Pillars')
            for z in (.12,2.06):box(i,front,z,.77,.71,.22,cream,'Pillars')
            cyl(i,front,2.27,.15,.19,iron)
            ball(i,front,2.59,.18,light,1,1.39,'Glow')
    for j in range(-6,7):
        u=j*.23
        z=2.27-.211*u*u
        cyl(x+u,front,.16,.046,z-.16,iron)
        if j<6:rod((x+u,front,z),(x+u+.23,front,2.27-.211*(u+.23)**2),.114,iron)
    for z in (.26,.71,1.71):box(x,front,z,3.05,.11,.099,iron,'Fence')
    prism('Sigil',[(x+u,front-.16,z) for u,z in [(-.48,1.77),(.48,1.77),(.38,1.11),(0,.83),(-.38,1.11)]],(0,.1,0),gold)
    motif(x,front-.22,1.36,'player_house',.68,beam)


def corner_store(signage):
    """LOT-B r1c3. Stocked shelves under the awning replace the lower windows."""
    from houses import honey_pane
    w,d,h=7.68,7.24,4.52
    a,y=w/2,-d/2
    body(w,d,h,cream,beam)
    roof(0,0,h,w+.81,d+.83,2.77,'rose',0,True)
    gable(0,y,h-.05,w,2.73,d,cream)
    chimney(1.63,.88,5.84,2.13,stone)
    pane=honey_pane()
    # Matching gables on the two street elevations.
    with local(-a,0,0,-pi/2):
        box(0,.69,3.54,4.18,1.44,.95,cream,'Walls')
        gable(0,-.04,4.42,4.21,2.07,2.56,cream)
        roof(0,1.12,4.52,4.85,3.1,2.26,'rose',0,True)
    for angle,width,yy in ((0,w,y),(-pi/2,d,-a)):
        with local(rot=angle):
            for u in (-width/2,-1.16,1.16,width/2):
                box(u,yy-.104,.12,.19,.23,4.36,beam,'Beams')
            window(0,yy-.12,4.57,1.01,1.24,beam,flowers=True,pane=pane)
            for s in (-1,1):
                u=width*.54 if not angle else 2.37
                rod((s*u,yy-.44,4.49),(0,yy-.44,6.83 if angle else 7.3),.12,gold,'Brass')
            awning(0,yy-.07,3.96,width+.68,1.61,red,white,.83)
            for u in (-width/2+.24,width/2-.24):
                box(u,yy-1.42,.09,.116,.14,3.04,beam,'Pillars')
            # Shadowed recesses with individual bottles and wrapped goods.
            for u in ((-2.37,2.37) if not angle else (0,)):
                box(u,yy-.12,.78,2.16,.19,1.97,dark,'Props')
                for k in range(2):
                    z=.91+.82*k
                    box(u,yy-.31,z,2.23,.52,.11,oak,'Props')
                    for j in range(4):
                        x=u-.77+.51*j
                        m=[plum,wine,green,gold][(j+2*k)%4]
                        ball(x,yy-.42,z+.32,.199,m,.94,1.09,'Stock')
                        cyl(x,yy-.42,z+.44,.081,.21,m)
                        cyl(x,yy-.42,z+.64,.097,.063,cream)
                box(u,yy-.25,2.67,2.22,.47,.12,oak,'Eaves')
            if angle:
                for s in (-1,1):
                    window(s*2.35,yy,1.37,.78,1.07,pane=pane)
                    goods(s*2.19,yy-.92,1.84)
                cargo(.08,yy-.95,.12,.89,True)
                lamp(2.81,yy-1.22,2.26,35)
    door(0,y-.06,.24,1.63,2.63,True,beam)
    goods(-2.39,y-.96,2.06)
    lamp(-1.16,y-1.29,2.43,54)
    # Brass-bound chest and a hanging coin purse over the aisle.
    with local(2.21,y-1.07,.12):
        box(0,0,0,1.97,.91,.86,oak,'Props')
        rod((-.99,0,.81),(.99,0,.81),.92,beam,'Props',12)
        for u in (-.81,0,.81):
            box(u,-.47,.02,.12,.059,.84,gold,'Brass')
            rod((u-.061,0,.81),(u+.061,0,.81),.96,gold,'Brass',12)
        box(0,-.53,.47,.31,.16,.34,gold,'Brass')
        ball(0,-.64,.63,.057,dark,name='Brass')
    cargo(3.83,y-.65,.12,.89,True)
    box(2.28,y-.93,5.92,.13,1.95,.15,beam,'Beams')
    rod((2.28,y-.03,5.07),(2.28,y-1.32,5.91),.101,gold,'Brass')
    banner(2.28,y-1.75,5.96,'shop',wine,1.05)
    if signage:
        with local(-a,0,0,-pi/2):
            purse_standard()
    ball(0,0,7.36,.166,gold,name='Brass')


def auction_yard():
    """LOT-C r1c4. Office on the left, fenced yard and fabric canopy on the right."""
    from houses import honey_pane
    pane=honey_pane()
    with local(-4.27,-.63,.11):
        y=-4.61
        body(6.34,9.22,5.51,cream,pale)
        roof(0,0,5.51,7.11,9.92,1.98,'rose',.46,True)
        door(0,y,.62,1.51,2.95,True,beam)
        steps(0,y-.21,3.98,3,pale)
        box(0,y-.74,5.18,6.41,1.61,.39,pale,'Lintels')
        gable(0,y-1.49,5.57,6.42,1.89,2.58,cream)
        for t in (-1,1):
            window(1.47*t,y,1.04,.67,2.32,beam,rounded=True,pane=pane)
            column(t*2.52,y-1.19,.04,5.21,pale,.34)
            rod((t*3.39,y-1.62,5.54),(0,y-1.62,7.55),.26,pale,'Lintels')
            cyl(t*3.01,y-1.21,5.67,.17,.59,gold,.02)
        ball(0,y-1.62,6.39,.47,beam,.21,1,'Medal')
        for s in (-1,1):cyl(.14*s,y-1.77,6.12,.044,.52,gold)
        banner(0,y-1.77,5.24,'slave_market',wine,.96)
        with local(3.17,0,0,pi/2):
            for u in (-3.29,-1.1,1.1,3.29):
                window(u,0,1.11,.86,2.13,beam,rounded=True,pane=pane)
                arch(u,-.19,.93,1.19,2.56,pale,.15,None)
                box(u,-.12,3.99,.92,.19,.56,beam,'Frames')
                for t in (-1,0,1):box(u+.23*t,-.26,4.04,.105,.08,.42,oak,'Frames')
            awning(-1.04,0,3.88,3.96,1.75,red,cream,.52)
            for u in (-2.83,.77):box(u,-1.63,.04,.13,.14,3.32,beam,'Beams')
    # Closely spaced stakes wrap around the yard with an unobstructed passage.
    def run(x,y,length,angle=0):
        with local(x,y,0,angle):
            n=round(length/.37)
            for j in range(n):
                u=length*(j+.5)/n
                h=2.21+rng.uniform(-.12,.12)
                m=rng.choice([oak,oak,wear])
                cyl(u,0,.11,.193,h,m,n=7,name='Palisade')
                cyl(u,0,.11+h,.193,.42,m,.018,7,'Palisade')
            for z in (.54,1.96):box(length/2,.16,z,length,.13,.17,beam,'Fence')
    run(-1.1,-5.22,3.23)
    run(4.76,-5.22,2.94)
    run(7.7,-5.22,11.44,pi/2)
    run(7.7,6.22,8.85,pi)
    run(-1.14,6.22,2.28,-pi/2)
    # A short barred return with a separate striped cover at the office.
    for j in range(9):cyl(-.93+j*.254,-4.4,.11,.056,2.51,iron,n=8)
    for z in (.26,2.42):box(.09,-4.4,z,2.21,.12,.17,iron,'Fence')
    for x in (2.12,4.76):
        box(x,-5.22,.11,.29,.31,2.83,beam,'Fence')
        cyl(x,-5.22,2.92,.17,.39,gold,.021)
    cargo(-.38,-5.94,.11,.97)
    cargo(6.94,-5.98,.11,.92)
    cargo(5.83,-5.87,.11,.86,True)
    with local(3.51,2.91):
        box(0,0,.11,5.41,4.19,.92,beam,'Walls')
        for j in range(13):box(0,-1.95+.326*j,1.03,5.57,.304,.14,oak,'Deck')
        steps(0,-2.14,2.36,6,oak)
        box(0,.35,1.19,1.43,.74,1.15,oak,'Props')
        box(0,.35,2.32,1.63,.89,.14,beam,'Props')
        box(0,-.054,1.41,.94,.068,.59,gold,'Brass')
        for s in (-1,1):
            for t in (-1,1):
                cyl(s*2.45,t*1.83,1.17,.102,4.51,beam,name='Pillars')
                ball(s*2.45,t*1.83,5.71,.14,gold,name='Brass')
            lamp(s*2.45,-1.87,4.42,51)
        corners=[(-2.51,-1.91),(2.51,-1.91),(2.51,1.91),(-2.51,1.91)]
        for idx,(x,y) in enumerate(corners):
            u,v=corners[(idx+1)%4]
            def cloth_point(i,r):
                f=i/16
                return ((x+(u-x)*f)*r,(y+(v-y)*f)*r,
                        6.51-1.01*r-.39*sin(pi*f)*r-.16*sin(pi*r)+.055*cos(i*pi)*r)
            for j in range(16):
                for k in range(4):
                    pts=[cloth_point(i,r/4) for i,r in [(j,k),(j,k+1),(j+1,k+1),(j+1,k)]]
                    prism('Canvas',pts if k else pts[:3],(0,0,-.049),[wine,scarlet][j%2])
                rod(cloth_point(j,1),cloth_point(j+1,1),.072,gold,'Brass')
        ball(0,0,6.63,.17,gold,name='Brass')


def rose_palace():
    """EST-GR right. Retain the single portal and Tier II tile palette."""
    from houses import honey_pane
    pane=honey_pane()
    w,d,h=7.92,6.64,7.13
    a,y=w/2,-d/2
    body(w,d,h,pale,cream,3.54)
    roof(0,0,h,w+.7,d+.65,1.52,'rose',.89)
    # A lower pink cupola with gold ribs, framed by four corner pinnacles.
    dome(0,.15,h+.92,2.44,roofs['rose'][2])
    for z,b,t,m in [(3.36,.41,.13,gold),(3.51,.49,.21,pale),(6.61,.36,.15,cream),
                    (6.81,.44,.11,gold),(6.96,.68,.22,pale)]:
        box(0,0,z,w+b,d+b,t,m,'Eaves')
    for s in (-1,1):
        for v in (y,-y):
            x=s*(a-.12)
            box(x,v,.11,.41,.44,7.43,cream,'Pillars')
            box(x,v,7.31,.61,.58,.21,pale,'Lintels')
            cyl(x,v,7.53,.174,.75,gold,.024)
            ball(x,v,8.29,.087,gold,name='Brass')
    chimney(2.84,1.46,7.32,1.56,stone)
    flower=colors('A61139 F45082 FE9BB5 F7D29C')
    with local(-a,0,0,-pi/2):
        for x in (-1.92,1.92):
            for z in (1.01,4.39):
                window(x,0,z,1.11,1.71,beam,rounded=True,pane=pane)
            awning(x,0,3.34,2.42,.97,wine,red,.41)
            box(x,-.33,.12,2.32,.56,.47,cream,'Props')
            for i in range(7):bloom(x-.94+.31*i,-.41,.63,.286,flower)
        for x in (-2.97,0,2.97):
            column(x,-.19,.13,6.69,pale,.178)
            cyl(x,-.19,6.34,.192,.24,gold,.263)
        banner(0,-.55,6.57,'rose',wine,1.18)
        balcony(0,0,3.68,d-.58,pale,.68)
        for j in range(16):bloom(-2.87+j*.383,-.69,4.46+.085*sin(j),.25,flower)
    # The dress circle breaks at the entrance so it does not cross the curtain.
    front=y-.54
    box(0,y-.22,.19,3.58,.61,6.92,pink,'Walls')
    steps(0,front-.19,3.14,4,pale,wine)
    door(0,front-.04,.79,1.96,2.95,True,beam)
    curtains(0,front-.31,.81,2.43,3.11,wine)
    arch(0,front-.57,.76,2.77,3.87,pale,.24,None,False)
    arch(0,front-.62,.76,2.72,3.74,gold,.073,None,False)
    for s in (-1,1):
        u=2.76*s
        for z in (1.12,4.4):
            window(u,y,z,1.03,1.69,beam,rounded=True,pane=pane)
        awning(u,y,3.38,1.77,.79,wine,red,.37)
        for z,t in ((.33,3.24),(3.68,3.09)):
            column(s*1.65,front-.39,z,t,pale,.211)
            cyl(s*1.65,front-.39,z+t-.48,.181,.22,gold,.251)
        lamp(s*1.23,front-.43,2.8,43)
        box(u,y-.31,3.47,1.98,.62,.34,pale,'Eaves')
        for i in range(6):bloom(u-.73+i*.29,y-.49,3.93,.245,flower)
        planter(s*3.42,y-1.11,.12,1.13,flower)
        trail(3.77*s,y-.39,2.61,2.59,flower)
        # Paired sculpted, draped attendants, each with a small gold garland.
        with local(2.17*s,y-1.53,.12):
            box(0,0,0,1.01,.92,1.18,cream,'Pillars')
            box(0,-.48,.24,.68,.086,.76,pink,'Carving')
            for z in (0,1.09):box(0,0,z,1.17,1.02,.16,pale,'Pillars')
            cyl(0,0,1.24,.42,.93,white,.194,10,'Carving')
            ball(0,0,2.28,.27,white,.76,1.41,'Carving')
            ball(0,0,2.82,.21,white,1,1.24,'Carving')
            ball(0,.079,3.03,.124,white,name='Carving')
            for side in (-1,1):
                rod((.19*side,0,2.44),(.35*side,-.11,2.03),.138,white,'Carving',8)
                rod((.35*side,-.11,2.03),(.13*side,-.34,2.24),.114,white,'Carving',8)
                for i in range(3):ball(.11*side*i,-.36,2.18+.04*i,.076,gold,name='Brass')
    arch(0,front-.38,4.51,3.45,3.58,pale,.24,wine,False)
    arch(0,front-.57,4.51,3.31,3.46,gold,.099,None,False)
    ball(0,front-.66,6.09,1.23,gold,.15,1,'Medal',24)
    ball(0,front-.81,6.09,1.11,wine,.14,1,'Medal',24)
    motif(0,front-1,6.09,'rose',1.61)
    for z in (4.63,8.32):
        ball(0,front-.81,z,.21,gold,.71,1.58,'Brass')
