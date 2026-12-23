"""Reusable facade details for the town library. Local front is -Y, units are metres."""
import math
import random

import lib as L


def srgb(code):
    values = (int(code[i:i+2], 16) / 255 for i in (0, 2, 4))
    return tuple(v / 12.92 if v <= .04045 else ((v + .055) / 1.055)**2.4 for v in values)


def arch(x, y, z, width, height, stones, trim=.20, count=11):
    """Segmented semicircle with a projecting keystone. Return the spring height."""
    r = width / 2
    spring = z + height - r
    if spring <= z or count < 3 or count % 2 == 0:
        raise ValueError("Use a positive jamb height and an odd number of wedges")
    steps = max(1, round((spring-z)/.38))
    for sign in (-1, 1):
        for i in range(steps):
            bottom = z + i*(spring-z)/steps
            L.box(x+sign*r, y-.21, bottom, x+sign*(r+trim), y+.015,
                  bottom+(spring-z)/steps-.012, stones[i % len(stones)], .012, "jamb")
    for i in range(count):
        key = i == count//2
        a, b = math.pi*i/count+.006, math.pi*(i+1)/count-.006
        outer = r + trim + (.085 if key else 0)
        section = [(r, a), (outer, a), (outer, b), (r, b)]
        verts = [(x+rad*math.cos(t), depth, spring+rad*math.sin(t))
                 for depth in (y-.21-(.055 if key else 0), y)
                 for rad, t in section]
        faces = [(0, 1, 2, 3), (7, 6, 5, 4)]
        faces.extend((j, j+4, (j+1)%4+4, (j+1)%4) for j in range(4))
        obj = L.poly(verts, faces, stones[i % len(stones)], "keystone" if key else "voussoir")
        bevel = obj.modifiers.new("Edge", "BEVEL")
        bevel.width, bevel.segments = .009, 2
    return spring


def fanlight(x, y, z, width, glass, rail, spokes=5):
    """Radial glazing above an entrance or sash."""
    r = width/2
    points = [(x+r*math.cos(i*math.pi/24), y, z+r*math.sin(i*math.pi/24)) for i in range(25)]
    L.poly(points, [tuple(range(25))], glass, "fanlight")
    L.box(x-r, y-.06, z-.04, x+r, y+.01, z+.04, rail, .008, "transom")
    for i in range(1, spokes+1):
        a = i*math.pi/(spokes+1)
        L.beam((x, y-.025, z), (x+r*math.cos(a), y-.025, z+r*math.sin(a)), .038, rail)
    L.sphere(x, y-.06, z, .10, L.GOLD, scale=(1, .45, 1))


def portal(x, y, z, width, height, stones, glass, wood=L.WOOD):
    """Boarded entrance with iron straps, studs and brass handle."""
    spring = arch(x, y, z, width, height, stones)
    fanlight(x, y-.08, spring, width, glass, L.TIMBER)
    r = width/2
    L.box(x-r, y-.04, z, x+r, y, spring, L.TIMBER, name="door_recess")
    for i in range(8):
        u = x-r+i*width/8
        L.box(u+.006, y-.091, z+.01, u+width/8-.006, y-.035, spring-.04, wood, .008, "door_board")
    for fraction in (.18, .81):
        h = z + (spring-z)*fraction
        L.box(x-r, y-.14, h-.04, x+r*.23, y-.09, h+.04, L.IRON, .012, "strap")
        for t in (-.87, -.45, .13):
            L.sphere(x+r*t, y-.144, h, .033, L.GOLD)
    L.sphere(x+.66*r, y-.18, z+.48*(spring-z), .079, L.GOLD)
    for i in range(2):
        L.box(x-r-.32+i*.08, y-.82+i*.32, z-.24+i*.12,
              x+r+.32-i*.08, y+.04, z-.12+i*.12, stones[i % len(stones)], .025, "tread")


def flower_box(x, y, z, width, blooms, seed=7):
    """Seeded clusters with petal geometry. Z is the bottom of the trough."""
    rng = random.Random(seed)
    for h in (0, .13):
        L.box(x-width/2, y-.40, z+h, x+width/2, y, z+h+.12, L.WOOD, .012, "trough")
    for sign in (-1, 1):
        u = x+sign*width*.38
        L.box(u-.036, y-.42, z-.02, u+.036, y-.39, z+.26, L.IRON, .008, "band")
        L.beam((u, y, z-.28), (u, y-.34, z), .065, L.TIMBER)
    for i in range(max(3, round(width*7))):
        u, v, h = x+rng.uniform(-.45, .45)*width, y-rng.uniform(.13, .39), z+rng.uniform(.27, .43)
        L.sphere(u, v, h-.04, .16, L.LEAF, sub=1, scale=(1, .91, .87)).name = "foliage"
        color = rng.choice(blooms)
        for k in range(5):
            angle = i+k*math.tau/5
            L.sphere(u+.069*math.cos(angle), v-.075, h+.054*math.sin(angle)+.077,
                     .062, color, sub=1).name = "petal"
        L.sphere(u, v-.11, h+.082, .043, L.GOLD, sub=1).name = "pollen"


def sash(x, y, z, width, height, glass, shutter, frame=L.TIMBER):
    """Mullioned window with paired boarded shutters and separate lintel."""
    L.window_y(x, y, z+height/2, width, height, glass=glass, frame=frame)
    r = width/2
    for sign in (-1, 1):
        start = x+sign*(r+.14)
        end = start+sign*width*.33
        for i in range(3):
            u = start+i*(end-start)/3
            L.box(u, y-.112, z, u+(end-start)/3-sign*.01, y-.055,
                  z+height, shutter, .008, "shutter")
        for h in (z+.18, z+height-.18):
            L.box(start, y-.149, h-.044, end, y-.108, h+.044, frame, .008, "rail")
        L.beam((start, y-.13, z+.22), (end, y-.13, z+height-.22), .053, frame)
    for h in (z-.105, z+height+.075):
        L.box(x-r-.19, y-.24, h-.06, x+r+.19, y, h+.06, frame, .014, "moulding")


def scroll_straps(x, y, z, width, height):
    """Forked hinges and a drop pull for a legible silhouette at half scale."""
    r = width/2
    for level in (.18, .81):
        h = z + (height-r)*level
        for sign in (-1, 1):
            p = (x-.24*r, y-.154, h)
            for u, v in ((.05, .13), (.27, .16), (.38, .11)):
                q = (x+u*r, y-.154, h+sign*v)
                L.beam(p, q, .068, L.IRON)
                p = q
            L.sphere(*p, .05, L.GOLD)
    h = z+.48*(height-r)
    for i in range(12):
        def point(t):
            return (x+.66*r+.085*math.cos(t), y-.22, h-.105+.11*math.sin(t))
        L.beam(point(math.tau*i/12), point(math.tau*(i+1)/12), .037, L.GOLD)


def hanging_sprays(x, y, z, width, blooms):
    """Leaf trails and uneven blooms spilling from a window box."""
    for side in (-1, 1):
        for i in range(5 if side == -1 else 3):
            u = x + side*(width*.38 + .068*(-1)**i)
            h = z+.26-i*.105
            L.sphere(u, y-.46, h, .128, L.LEAF, scale=(1, .72, 1.15)).name = "foliage"
            if i%2 == 0:
                for k in range(5):
                    a = k*math.tau/5
                    L.sphere(u+.061*math.cos(a), y-.545, h+.061*math.sin(a),
                             .062, blooms[(i//2) % len(blooms)]).name = "petal"
                L.sphere(u, y-.595, h, .04, L.GOLD).name = "pollen"
