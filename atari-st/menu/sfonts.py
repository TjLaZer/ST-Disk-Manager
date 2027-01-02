# smooth letters in 4 shades, 16 and 32 lines high, from the same free fonts -> sfont/sf_*.bin and ../src/sfont.h (through emb.sh)
# a font: u16 offsets of 95 letters, u8 widths of 95 (+1), then rows: words of plane 0 and words of plane 1
from PIL import Image,ImageDraw,ImageFont
import glob,subprocess,struct,os
os.makedirs('sfont',exist_ok=True)
def find(n): return subprocess.check_output(['fc-match','-f','%{file}',n]).decode()
P=glob.glob('/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf')[0]
F=[('SERIF',find('DejaVu Serif:bold'),{12:9.6,16:12.6}),('COMIC',find('Comic Relief:bold'),{12:10.8,16:14}),('ROUND',P,{12:11,16:13.2})]
show=Image.new('L',(1300,520),0); yy=4
for n,f,sz in F:
    for h,bw in ((12,0),(12,1),(16,0),(32,0)):
        k=2 if h==32 else 1; ft=ImageFont.truetype(f.replace('Bold','Medium') if n=='ROUND' and h==12 else f,sz[16]*2 if h==32 else sz[h]); asc,_=ft.getmetrics(); base={12:9,16:12,32:24}[h]; off=[];wid=[];data=b''; x0=4
        for c in range(32,127):
            im=Image.new('L',(64,h+8),0); d=ImageDraw.Draw(im)
            if bw: d.fontmode='1' if n=='SERIF' else 'L'
            d.text((8,base-asc),chr(c),font=ft,fill=255)
            if bw: im=im.point(lambda v:255 if v>=(135 if n=='ROUND' else 105) else 0)
            bb=im.getbbox()
            if c==32 or not bb: off.append(len(data)); wid.append(4 if h==12 else 5*k); w=5*k; im=None
            else:
                a,b=bb[0],bb[2]
                while a<b and max(im.getpixel((a,y)) for y in range(h))<43: a+=1
                while b>a and max(im.getpixel((b-1,y)) for y in range(h))<43: b-=1
                w=b-a; off.append(len(data)); wid.append(w+k)
            nw=(w+k+15)//16 if im else 1
            for y in range(h):
                l=[0]*(nw*16)
                if im:
                    for x in range(w):
                        v=im.getpixel((a+x,y)); l[x]=(v>=43)+(v>=128)+(v>=213)
                for p in (0,1):
                    for q in range(nw): data+=struct.pack('>H',sum(((l[q*16+b_]>>p)&1)<<(15-b_) for b_ in range(16)))
            if im and c>=65 and x0<1230: show.paste(im.crop((a,0,b,h)),(x0,yy)); x0+=w+k
        assert len(data)<65536 and max(wid)<48; open('sfont/sf_%s%d%s.bin'%(n,h,'B' if bw else ''),'wb').write(struct.pack('>95H',*off)+bytes(wid)+b'\0'+data); print(n,h,bw,len(data),max(wid)); yy+=h+4
