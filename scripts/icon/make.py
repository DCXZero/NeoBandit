"""
Makes every icon and banner of the app from the pictures in this folder: python3 scripts/icon/make.py
Needs Pillow, numpy, scipy and the Inter font.
"""
import io, os, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd

NAME='NeoBandit'
HERE=os.path.dirname(os.path.abspath(__file__))+'/'
ROOT=os.path.normpath(HERE+'../..')+'/'

from scipy import ndimage as nd
img=np.array(Image.open(HERE+'raccoon-android.jpg').convert('RGB')).astype(float)
# The head, outline included: raccoon-small.png is the same drawing cut out, 711 pixels wide at (156, 215 - 57).
s=np.zeros((1024,1024),bool); cut=np.array(Image.open(HERE+'raccoon-small.png').getchannel('A'))>127
s[158:158+cut.shape[0],156:156+cut.shape[1]]=cut
# smooth background: fitted where there's neither head nor glow
N=1024; yy,xx=np.mgrid[0:N,0:N]/N-.5; far=nd.distance_transform_edt(~s)>95
centers=[(i,j) for i in np.linspace(-.6,.6,6) for j in np.linspace(-.6,.6,6)]
def basis(x,y): return np.stack([np.ones_like(x)]+[np.exp(-((x-c)**2+(y-r)**2)/(2*.27**2)) for r,c in centers],-1)
sel=np.zeros_like(far); sel[::8,::8]=True; sel&=far
B=basis(xx[sel],yy[sel]); L=1e-1*np.eye(B.shape[1]); L[0,0]=0
C=np.linalg.solve(B.T@B+L,B.T@img[sel])
bg=np.clip(basis(xx,yy)@C,0,255)
# head opaque, glow as what it adds to the background
diff=np.clip(img-bg,0,None); d=nd.distance_transform_edt(~s)
ga=diff.max(-1)/255*np.clip((140-d)/60,0,1); ga=np.where(ga<.012,0,ga)
soft=np.clip(nd.gaussian_filter(s.astype(float),1.2),0,1)
al=soft+(1-soft)*ga
glow=diff/np.maximum(diff.max(-1,keepdims=True),1)*255
col=(img*soft[...,None]+glow*((1-soft)*ga)[...,None])/np.maximum(al,1e-6)[...,None]
fg=np.dstack([col,al*255])
F=Image.fromarray(np.clip(fg,0,255).round().astype('uint8'),'RGBA')
# dither: no bands in the dark gradient
rng=np.random.default_rng(1)
def picture(x): return Image.fromarray(np.clip(x+rng.uniform(-.5,.5,x.shape),0,255).round().astype('uint8'),'RGB')
BG=picture(bg)
debug=np.dstack([bg.max(-1)*1.9+20,bg.min(-1)*.5,bg.min(-1)*.6+4]); DB=picture(debug)
# themed icon: the light parts
lum=nd.gaussian_filter(img@[.3,.59,.11],.8); inside=nd.gaussian_filter(nd.binary_erosion(s,iterations=9).astype(float),1.5)
M=np.zeros((N,N,4)); M[...,3]=np.clip((lum-34)/22,0,1)*inside*255; MONO=Image.fromarray(M.round().astype('uint8'),'RGBA')
K=.945; cy=525
def layer(i,size,k=K):  # head on the 108dp canvas, centred
    w=round(N*k*2); big=Image.new('RGBA',(N*2,N*2)); big.alpha_composite(i,(N//2,N//2+(512-cy)))
    c=N; h=N/2/k; return big.crop((round(c-h),round(c-h),round(c+h),round(c+h))).resize((size,size),Image.LANCZOS)
def full(b,size,k=K):
    o=b.convert('RGBA').resize((size*2,size*2),Image.LANCZOS); o.alpha_composite(layer(F,size*2,k)); return o.resize((size,size),Image.LANCZOS)
def visible(b,size,shape,k=K):
    o=full(b,1296,k).crop((216,216,1080,1080)); m=Image.new('L',(864*2,)*2); q=ImageDraw.Draw(m)
    if shape=='round': q.ellipse((8,8,1719,1719),fill=255)
    elif shape=='square': q.rounded_rectangle((8,8,1719,1719),330,fill=255)
    else: q.rectangle((0,0,1728,1728),fill=255)
    o.putalpha(m.resize(o.size,Image.LANCZOS)); return o.resize((size,size),Image.LANCZOS)
R=ROOT+'modules/lemuroid-app/src/'
def save(i,p,**k): os.makedirs(os.path.dirname(p),exist_ok=True); i.save(p,**k)
for q,m in (('mdpi',1),('hdpi',1.5),('xhdpi',2),('xxhdpi',3),('xxxhdpi',4)):
    c=round(108*m); l=round(48*m)
    save(layer(F,c),f'{R}main/res/drawable-{q}/lemuroid_launcher_foreground.webp',lossless=True,method=6)
    save(layer(MONO,c),f'{R}main/res/drawable-{q}/lemuroid_launcher_monochrome.webp',lossless=True,method=6)
    for v,b in (('main',BG),('debug',DB)):
        d=f'{R}{v}/res/mipmap-{q}/lemuroid_launcher'
        save(b.resize((c,c),Image.LANCZOS),d+'_background.png',optimize=True)
        save(visible(b,l,'square'),d+'.png',optimize=True); save(visible(b,l,'round'),d+'_round.png',optimize=True)
store=visible(BG,512,'full').convert('RGB')
save(store,R+'main/lemuroid_launcher-web.png',optimize=True); save(store,ROOT+'fastlane/metadata/android/en-US/images/icon.png',optimize=True)
save(visible(BG,160,'full').convert('RGB'),R+'main/res/mipmap-xhdpi/lemuroid_tv_channel.png',optimize=True)
def banner(w,h,isz,ix,tx,ts,sub=None):
    b=BG.crop((0,int(512-512*h/w),1024,int(512+512*h/w))).resize((w,h),Image.LANCZOS).convert('RGBA')
    # the head by itself: its box would hardly show on the same background
    big=layer(F,round(isz*1.5),.837); b.alpha_composite(big,(ix-round(isz*.25),h//2-big.height//2))
    d=ImageDraw.Draw(b); f=lambda n,s:ImageFont.truetype(f'/usr/share/fonts/opentype/inter/Inter-{n}.otf',s)
    d.text((tx,h//2-(ts*.38 if sub else 0)),NAME,font=f('Bold',ts),fill='white',anchor='lm')
    if sub: d.text((tx+2,h//2+ts*.58),sub,font=f('Medium',round(ts*.37)),fill='#c9d3e6',anchor='lm')
    return b.convert('RGB')
# The website's: rounded, to go on its dark pages.
for n,z in (('favicon',64),('icon-192',192),('icon',512)): save(visible(BG,z,'square'),f'{ROOT}docs/assets/{n}.png',optimize=True)
I=ROOT+'fastlane/metadata/android/en-US/images/'
save(banner(320,180,126,18,148,24).resize((320,180)),R+'main/res/mipmap-xhdpi/ic_banner.png',optimize=True)
save(banner(1280,720,504,72,592,96),I+'tvBanner.png',optimize=True)
save(banner(1024,500,400,56,470,78,'Retro games, made simple'),I+'featureGraphic.png',optimize=True)

# Windows and Linux: transparent, the head from side to side, as big as the other apps' icons. The glow only
# above and below it, and not in the small sizes, where it only blurs.
if os.path.isdir(ROOT+'desktop'):
    glow,small=Image.open(HERE+'raccoon.png'),Image.open(HERE+'raccoon-small.png')
    # The head in raccoon.png.
    box=(27,27,741,741)
    glow=glow.crop(box)
    # The glow fades out before the sides, instead of being cut.
    a=np.array(glow).astype(float); side=np.minimum(np.arange(714),np.arange(714)[::-1])/60
    head=nd.gaussian_filter((a[...,3]>250).astype(float),1)
    a[...,3]*=np.maximum(np.clip(side,0,1)[None,:],np.clip(head*1.6,0,1)); glow=Image.fromarray(a.round().astype('uint8'),'RGBA')
    fit=lambda i,z:i.resize((z,z),Image.LANCZOS)
    fit(glow,256).save(ROOT+'desktop/resources/app.png',optimize=True)
    data=[]
    # Also what Windows asks for at 125%, 150% and so on: it would blur another.
    for z in (16,20,24,30,32,36,40,48,60,64,72,96,128,256):
        b=io.BytesIO(); fit(small if z<=48 else glow,z).save(b,'PNG',optimize=True); data.append((z,b.getvalue()))
    o=struct.pack('<HHH',0,1,len(data)); at=6+16*len(data)
    for z,b in data: o+=struct.pack('<BBBBHHII',z%256,z%256,0,0,1,32,len(b),at); at+=len(b)
    open(ROOT+'desktop/src/windows/neobandit.ico','wb').write(o+b''.join(b for _,b in data))
