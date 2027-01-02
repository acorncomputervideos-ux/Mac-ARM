#!/usr/bin/env python3
"""The large icons of Porcelain and Nocturne (2.0): art/icons/pack.bin.

    make iconpack                   after a change to tools/icons.py
    iconpack.py OUT.bin [SHEET.png]

Each of tools/icons.py's drawings is made again 48 pixels across, with lines
a little softer: a program on a tile (white china by day, coloured glass by
night), and folders, disks, the Bin and documents as things of their own
(art/icons/base: 384 across). The system knows an icon by its 32 x 32
pixels, so programs need nothing new. The file is, little-endian: "NfIP",
the number of icons, the number of pictures, the packed length; for each
icon the FNV-1a hash of its pixels (src/toolbox/icons.h's) and the numbers
of its two pictures; then the pictures, 0xTTRRGGBB, in a zlib stream.
Original art. Needs Pillow and numpy.
"""
import re,sys,os,struct,zlib,colorsys,numpy as np
HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); BASE=os.path.join(HERE,'..','art','icons')
import icons
import browserart
from PIL import Image,ImageDraw,ImageFilter,ImageChops
from concurrent.futures import ProcessPoolExecutor
K=8; S=48*K                                   # drawn 8 times as large
icons.SS=12; icons.M=384; INK0=icons.INK
icons.INK=(.25,.24,.40)
FULL='gamesroom earshot doom innocent nightout nightout3d vector tennis pocket slime skirting routeone sundayrun nofault bedpan tall squarego baize nightfair telegraph wire relay'.split()
def art(n):
    c=getattr(icons,n)(); a=np.stack([np.array(v) for v in(c.r,c.g,c.b,c.a)],-1).reshape(384,384,4); al=np.maximum(a[...,3:],1e-6)
    return Image.fromarray((np.concatenate([a[...,:3]/al,a[...,3:]],-1).clip(0,1)*255).astype('u1'),'RGBA')
def mask(x0,y0,x1,y1,r):
    m=Image.new('L',(S,S)); ImageDraw.Draw(m).rounded_rectangle([x0*K,y0*K,x1*K-1,y1*K-1],r*K,fill=255); return m
def ramp(*cs):
    a=np.zeros((S,S,3)); t=np.linspace(0,1,S)*(len(cs)-1); i=np.minimum(t.astype(int),len(cs)-2); f=(t-i)[:,None]; c=np.array(cs,float)
    a[:]=(c[i]*(1-f)+c[i+1]*f)[:,None]; return Image.fromarray(a.astype('u1'))
def layer(col,m): i=Image.new('RGBA',(S,S),tuple(col)+(0,)); i.putalpha(m); return i
def scale(m,k): return m.point(lambda v:int(v*k))
def shadow(m,dy,blur,k,col=(20,16,60)): return layer(col,scale(ImageChops.offset(m,0,int(dy*K)).filter(ImageFilter.GaussianBlur(blur*K)),k))
def over(*ls):
    o=Image.new('RGBA',(S,S))
    for l in ls:
        if l: o=Image.alpha_composite(o,l)
    return o
T=(2.5,1.5,45.5,44.5); R=11.5
def rim(a,b,c,d,r,w,col,k): return layer(col,scale(ImageChops.subtract(mask(a,b,c,d,r),mask(a+w,b+w,c-w,d-w,r-w)),k))
def grad(cols,m): i=ramp(*cols).convert('RGBA'); i.putalpha(m); return i
def place(im,w,cx,cy):
    bb=im.getchannel('A').getbbox(); im=im.crop(bb); k=w*K/max(im.size); im=im.resize((max(1,round(im.width*k)),max(1,round(im.height*k))),Image.LANCZOS)
    o=Image.new('RGBA',(S,S)); o.paste(im,(round(cx*K-im.width/2),round(cy*K-im.height/2))); return o
def gloss(t):
    m=Image.new('L',(S,S)); ImageDraw.Draw(m).ellipse([-10*K,-26*K,58*K,23*K],fill=255); v=np.linspace(1,.12,S)[:,None]*np.ones((1,S)); return layer((255,255,255),ImageChops.multiply(ImageChops.multiply(m,t),Image.fromarray((v*255).astype('u1'))).point(lambda x:int(x*.42)))
def hue_of(a):
    p=np.asarray(a.resize((40,40))).reshape(-1,4)/255.; w=p[:,3]*(p[:,:3].max(1)-p[:,:3].min(1))+1e-6; c=(p[:,:3]*w[:,None]).sum(0)/w.sum(); return colorsys.rgb_to_hsv(*c)
GELS={'rose':((255,138,166),(200,34,96)),'sky':((110,188,255),(28,82,214)),'violet':((186,142,255),(98,46,206)),'teal':((104,220,208),(18,122,140)),'gold':((255,204,104),(232,118,26)),'green':((146,228,132),(36,146,76)),'ink':((130,122,190),(50,40,112))}
HUES=dict(jukebox='rose',letterbox='sky',calculator='teal',chess='teal',patience='green',dunfermline='green',shop='sky',installer='gold',paintbox='gold',notes='violet',note_pad='teal',stickies='violet',lightbox='violet',gauges='sky',foolscap='sky',galley='sky',ledger='violet',daybook='teal',partyline='gold',paperround='sky',radio='gold',parrot='violet',pressroom='teal',safetynet='violet',shoebox='teal',tinker='rose',unpacker='teal',tessel='rose',sleeper='rose',magpie='gold',flipside='green',nimby='rose',ninegreens='sky',knickknacks='sky',oompah='violet',quiznight='violet',paperwings='rose',waddlers='sky',lostcluster='rose',mugshot='sky',sketch='teal',engaged='teal',tincans='violet',puzzle='teal',scrapbook='teal',key_caps='violet',sonar='violet',vectorbook='gold')
def app(n,night):
    a=browserart.badge(3,9).convert('RGBA') if n=='web_browser' else art(n+'_app' if n!='application' else n); t=mask(*T,R); sh=[shadow(t,1.6,1.5,.42 if not night else .6),shadow(t,.5,.5,.25)]
    if n in FULL or n in('application','web_browser'):
        bb=a.getchannel('A').getbbox(); c=a.crop(bb); i=round(c.width*(0 if n=='web_browser' else .045 if n not in('telegraph','wire','relay','application') else .05)); c=c.crop((i,i,c.width-i,c.height-i)).resize((round(43*K),round(43*K)),Image.LANCZOS)
        # its own corners are rounder or squarer than the tile's: fill them with what is next to them
        bg=Image.new('RGBA',(S,S)); big=c.resize((round(50*K),round(50*K)),Image.BILINEAR); b2=Image.new('RGBA',(S,S)); b2.paste(big,(round(-1*K),round(-2*K)),big); b2=b2.filter(ImageFilter.GaussianBlur(2*K)); b2.putalpha(255)
        bg.alpha_composite(b2); o=Image.new('RGBA',(S,S)); o.paste(c,(round(T[0]*K),round(T[1]*K))); bg.alpha_composite(o); bg.putalpha(t)
        return over(*sh,bg,rim(*T,R,.6,(20,10,60),.45),rim(T[0]+.6,T[1]+.6,T[2]-.6,T[3]-.6,R-.6,.7,(255,255,255),.5 if night else .38))
    p=place(a,33,24,23); pm=p.getchannel('A')
    if not night:
        return over(*sh,grad([(255,255,255),(252,252,255),(232,234,246)],t),rim(*T,R,.55,(70,70,130),.42),rim(T[0]+.55,T[1]+.55,T[2]-.55,T[3]-.55,R-.55,.8,(255,255,255),.9),shadow(pm,1,.8,.30),p)
    g=GELS[HUES.get(n) or min((k for k in GELS if k!='ink'),key=lambda k:-abs(((colorsys.rgb_to_hsv(*[v/255 for v in GELS[k][1]])[0]-hue_of(a)[0]+.5)%1)-.5))]
    glow=Image.new('L',(S,S)); ImageDraw.Draw(glow).ellipse([4*K,30*K,44*K,62*K],fill=255); glow=ImageChops.multiply(glow.filter(ImageFilter.GaussianBlur(7*K)),t)
    return over(*sh,grad([g[0],g[1]],t),layer((255,255,255),scale(glow,.5)),gloss(t),shadow(pm,1.1,.9,.55,(10,0,40)),p,rim(*T,R,.6,(14,6,50),.5),rim(T[0]+.6,T[1]+.6,T[2]-.6,T[3]-.6,R-.6,.7,(255,255,255),.5))

BARE='sd_card usb_drive network speaker custom_icon'.split()
THING=dict(folder='folder',enclosing_folder='up',hard_disk='disk',startup_disk='start',bin_empty='bin',bin_full='full')
ON_PAPER=dict(mp3_doc='note',picture='picture',disk_image='disk',shared_library='shared',installer_doc='installer_doc',sample_doc='sample_app',torrent_doc='magpie_app',foolscap_document='foolscap_app',galley_document='galley_app',ledger_document='ledger_app')
def base(n,night):
    im=Image.open(os.path.join(BASE,'base','%s%d.png'%(n,night))).convert('RGBA')
    return im
def thing(im,w=45,cy=24):
    p=place(im,w,24,cy); m=p.getchannel('A'); return over(shadow(m,1.4,1.3,.34),shadow(m,.5,.5,.2),p)
def paper(n,night):
    o=thing(base('paper',night),46)
    if n in('document',): return o
    if n in('text_document','notes_doc','jotter_doc'):
        d=ImageDraw.Draw(o); c=(123,112,232,255) if n=='text_document' else (224,92,70,255) if n=='notes_doc' else (240,180,50,255)
        d.rounded_rectangle([13.5*K,12*K,25*K,14.4*K],1.2*K,fill=c)
        for k in range(5): d.rounded_rectangle([13.5*K,(19+k*4.2)*K,(34.5 if k<4 else 27)*K,(20.5+k*4.2)*K],.7*K,fill=(169,176,198,255))
        return o
    e=ON_PAPER.get(n)
    if e=='note': im=art('mp3_doc').crop((118,110,260,300))
    elif e=='picture': im=art('picture').crop((92,110,292,310))
    elif e=='disk': im=base('disk',0)
    elif e=='shared': im=art('shared_library').crop((92,150,292,290))
    elif e: im=art(e)
    else: im=art(re.sub(r'_(doc|document)$','_app',n))
    return over(o,place(im,23,24,28))
def draw(n,night):
    if n=='blank':
        t=mask(*T,R); sh=[shadow(t,1.6,1.5,.42 if not night else .6),shadow(t,.5,.5,.25)]
        if night: return over(*sh,grad(GELS['ink'],t),gloss(t),rim(*T,R,.6,(14,6,50),.5),rim(T[0]+.6,T[1]+.6,T[2]-.6,T[3]-.6,R-.6,.7,(255,255,255),.5))
        return over(*sh,grad([(255,255,255),(252,252,255),(232,234,246)],t),rim(*T,R,.55,(70,70,130),.42),rim(T[0]+.55,T[1]+.55,T[2]-.55,T[3]-.55,R-.55,.8,(255,255,255),.9))
    if n in THING: return thing(base(THING[n],night),45,24)
    if n in BARE: return thing(art(n),43)
    if n.endswith('_app') or n=='application': return app(n[:-4] if n!='application' else n,night)
    if n=='kernel': return thing(art(n),42)
    return paper(n,night)
def job(n):
    def small(im): 
        a=np.asarray(im).astype(float).reshape(48,K,48,K,4).transpose(0,2,1,3,4).reshape(48,48,K*K,4); al=a[...,3:].sum(2); c=(a[...,:3]*a[...,3:]).sum(2)/np.maximum(al,1e-6)
        al=(al[...,0]/K/K+.5).astype('u4'); c=(c+.5).astype('u4'); t=255-al; v=t<<24|c[...,0]<<16|c[...,1]<<8|c[...,2]; v[al==0]=0xff000000; return v.astype('<u4')
    pics=[small(draw(n,k)) for k in(0,1)]
    if n=='blank': return n,1,pics
    icons.SS,icons.M,icons.INK=4,128,INK0
    fam=icons.family(getattr(icons,n)()); icons.SS,icons.M,icons.INK=12,384,(.25,.24,.40)
    A=fam[b'l8mk']; chans=[]; d=fam[b'il32']; i=0
    for _ in range(3):
        o=bytearray()
        while len(o)<1024:
            b=d[i]
            if b<128: o+=d[i+1:i+2+b]; i+=b+2
            else: o+=bytes([d[i+1]])*(b-125); i+=2
        chans.append(o)
    h=2166136261
    for k in range(1024):
        v=(255-A[k])<<24|chans[0][k]<<16|chans[1][k]<<8|chans[2][k] if A[k] else 0xff000000
        h=(h^v)*16777619&0xffffffff
    return n,h,pics
if __name__=='__main__':
    names=['blank']+re.findall(r'^def (\w+)\((?:c=None)?\):',open(os.path.join(HERE,'icons.py')).read(),re.M)
    names=[n for n in names if n not in('preview','main')]
    with ProcessPoolExecutor(os.cpu_count() or 1) as ex: got=list(ex.map(job,names))
    pics,at,rows=[],{},[]
    for n,h,ps in got:
        ix=[]
        for p in ps:
            b=p.tobytes()
            if b not in at: at[b]=len(pics); pics.append(b)
            ix.append(at[b])
        rows.append((h,*ix))
    z=zlib.compress(b''.join(pics),9)
    open(sys.argv[1],'wb').write(b'NfIP'+struct.pack('<III',len(rows),len(pics),len(z))+b''.join(struct.pack('<IHH',*r) for r in rows)+z)
    print('%d icons, %d pictures, %d KB'%(len(rows),len(pics),len(z)//1024))
    if len(sys.argv)>2:
        W=18; H=(len(rows)+W-1)//W; sh=Image.new('RGB',(W*56,H*112))
        for k,bg in((0,(255,255,255)),(1,(42,33,88))):
            sh.paste(bg,(0,k*H*56,W*56,(k+1)*H*56))
            for i,(n,h,ps) in enumerate(got):
                v=ps[k]; a=np.stack([v>>16&255,v>>8&255,v&255,255-(v>>24)],-1).astype('u1'); im=Image.fromarray(a,'RGBA'); sh.paste(im,(i%W*56+4,(k*H+i//W)*56+4),im)
        sh.save(sys.argv[2])
