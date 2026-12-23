"""Generate private review sheets from actual PNGs, never publish original panels."""
import sys,json,textwrap,io,hashlib,base64,math
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
art=Path(__file__).resolve().parents[1]
ledger=json.loads((art/'OVERNIGHT_BATCH_STATUS.json').read_text())
root=Path(sys.argv[1]).resolve()
assert not root.is_relative_to(art.parents[2])
stage=root/'staging'
dest=root/'Review'
sheets=dest/'comparisons'
sheets.mkdir(parents=True,exist_ok=True)
fontroot=Path('/usr/share/fonts/truetype/dejavu')
def font(size,serif=False,bold=False):
    return ImageFont.truetype(str(fontroot/('DejaVu'+('Serif' if serif else 'Sans')+('-Bold' if bold else '')+'.ttf')),size)
night='#251b2c'
bone='#fff8e9'
berry='#7e2944'
gold='#e8bd78'
ink='#382b37'
muted='#735963'
paper='#ede4d9'
def place(canvas,im,x,y,w,h,trim=True):
    im=im.convert('RGBA')
    if trim:im=im.crop(im.getbbox())
    im.thumbnail((w,h),Image.Resampling.LANCZOS)
    canvas.paste(im,(round(x+(w-im.width)/2),round(y+(h-im.height)/2)),im)
def web(im,limit=860):
    im=im.convert('RGBA')
    im.thumbnail((limit,limit),Image.Resampling.LANCZOS)
    b=io.BytesIO()
    im.save(b,'WEBP',quality=92,method=3)
    return 'data:image/webp;base64,'+base64.b64encode(b.getvalue()).decode()
def read(p):
    with Image.open(p) as im:return im.convert('RGBA')
def write(img,x,y,text,size=18,color=ink,serif=False,bold=False):
    ImageDraw.Draw(img).text((x,y),text,color,font(size,serif,bold))
def label(a):
    return a['id']+'   '+a['name'] if a['category']=='house' else a['name']
def line(img,x,y,text,w):
    for i,ln in enumerate(textwrap.wrap(text,w)):write(img,x,y+i*24,ln,18)
def card(img,x,y,w,h,c=bone):
    ImageDraw.Draw(img).rounded_rectangle((x,y,x+w,y+h),radius=10,fill=c)

ids=ledger['building_queue']+ledger['prop_pilots']
assets={a['id']:a for a in ledger['assets']}
rows=[]
master=Image.new('RGB',(2220,175+math.ceil(len(ids)/6)*310+67),night)
write(master,56,29,'Velvet Crown',58,bone,True)
write(master,59,111,'TOWN ART    /    WORKING REVISION  0.2                                      54 BUILDINGS     +     3 PROPS',21,gold,False,True)
write(master,1819,67,'PENDING OWNER REVIEW',21,gold,False,True)
for i,id in enumerate(ids):
    a=assets[id]
    assert a['phase']=='PENDING_OWNER_REVIEW'
    r=a['reference']
    panel=root/'panels'/(id+'.png')
    assert hashlib.sha256(panel.read_bytes()).hexdigest()==r['panel_sha256']
    ref=read(panel)
    p=stage/id
    old,now=[read(p/v/(id+'.png')) for v in ('v01','v02')]
    scales=[read(p/'v02'/f'zoom_{s}.png') for s in (100,50,25)]
    W,H=scales[0].size
    x,y=36+i%6*360,170+i//6*310
    card(master,x,y,348,297,paper)
    place(master,now,x+9,y+8,329,218)
    write(master,x+13,y+230,f'{i+1:02}   /   '+a['district'].upper(),13,berry,False,True)
    title=label(a).replace('The Golden Rose / The Golden Rose','Golden Rose III')
    write(master,x+13,y+253,title,18 if len(title)<28 else 15,ink,True)
    page=Image.new('RGB',(1920,1360),paper)
    pen=ImageDraw.Draw(page)
    pen.rectangle((0,0,1920,125),fill=night)
    write(page,42,19,f'VELVET CROWN    /    TOWN ART     •     {i+1:02}  /  {len(ids)}     •     '+a['district'].upper(),18,gold,False,True)
    write(page,40,52,label(a),38,bone,True)
    write(page,1540,43,'PENDING OWNER REVIEW',21,gold,False,True)
    write(page,1540,78,id,18,bone)
    for x,w,title,im in [(35,465,'REGISTERED PANEL',ref),(515,670,'BLENDER   /   v0.1',old),(1200,685,'BLENDER   /   v0.2',now)]:
        card(page,x,152,w,493)
        write(page,x+18,166,title,17,berry,False,True)
        place(page,im,x+13,200,w-26,430)
    write(page,44,662,r['sheet']+'   /   '+r['panel'],17,muted)
    write(page,530,662,'8 samples    •    Cycles CPU',17,muted)
    write(page,1214,662,f'16 samples    •    {W} × {H} runtime    •    20 px/m',17,muted)
    for x,title,body in [(40,'FIRST PASS',a['v01']['critique']),(660,'WHAT CHANGED',a['v02']['changes']),(1280,'REVIEW POINT',a['limitations'][0])]:
        write(page,x,708,title,17,berry,False,True)
        line(page,x,742,body,55)
    card(page,34,843,1852,479,'#d7cabe')
    for j,(im,x,w) in enumerate(zip(scales,(54,992,1540),(921,515,316))):
        write(page,x+7,861,['100%','50%','25%'][j]+'    /    '+str(im.width)+' × '+str(im.height),17,ink,False,True)
        place(page,im,x,895,w,405)
    write(page,43,1329,'v0.2    /    Runtime snapshots cropped to content. Large lots fitted to sheet. Original pixel sizes in zoom PNG files.',15,muted)
    page.save(sheets/(id+'.jpg'),quality=93,subsampling=0)
    item=dict(id=id,name=label(a),district=a['district'],category=a['category'],ref=r['sheet']+' / '+r['panel'],review=a['limitations'][0],change=a['v02']['changes'],critique=a['v01']['critique'],dims=[W,H],images=[web(ref),web(old,1200),web(now,1200)]+[web(z,1024) for z in scales])
    if a['v02'].get('auras'):
        for k in ('owned','free'):
            item['images'].append(web(Image.alpha_composite(now,read(p/'v02'/('aura_'+k+'.png')))))
    rows.append(item)
master.save(dest/'Contact.jpg',quality=94,subsampling=0)
html=(art/'batch/gallery.html').read_text().replace('/*DATA*/[]',json.dumps(rows,ensure_ascii=False))
(dest/'Velvet_Crown.html').write_text(html)
print(len(rows),'cards')
