# 16-line title fonts from free fonts -> font.h
from PIL import Image,ImageDraw,ImageFont
import glob,subprocess
def find(n): return subprocess.check_output(['fc-match','-f','%{file}',n]).decode()
F=[('SERIF',find('DejaVu Serif:bold'),12,1,0),('COMIC',find('Comic Relief:bold'),14,8,105),('POSTER',glob.glob('/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf')[0],13,8,120)]
o='/* made by fonts.py: DejaVu Serif Bold, Comic Relief (OFL), Poppins Bold (OFL), drawn 16 lines high */\n'
im2=Image.new('1',(900,160),1); dd=ImageDraw.Draw(im2)
for k,(n,f,sz,ss,th) in enumerate(F):
    ft=ImageFont.truetype(f,sz*ss); 
    try:
        if n=='COMIC': pass
    except: pass
    asc,desc=ft.getmetrics(); cap=ft.getbbox('H'); base=13; w=[];rows=[]
    for c in range(32,127):
        ch=chr(c)
        if ss>1:
            im=Image.new('L',(24*ss,20*ss),0); ImageDraw.Draw(im).text((3*ss,base*ss-asc),ch,font=ft,fill=255); im=im.resize((24,20),Image.BOX).point(lambda v:255 if v>=th else 0).convert('1')
        else:
            im=Image.new('1',(24,20),0); d=ImageDraw.Draw(im); d.fontmode='1'; d.text((3,base-asc),ch,font=ft,fill=1)
        bb=im.getbbox()
        if not bb: w.append(5); rows.append([0]*16); continue
        g=[]
        for y in range(16):
            v=0
            for x in range(16):
                xx=bb[0]+x
                if xx<24 and im.getpixel((xx,y)): v|=0x8000>>x
            g.append(v)
        w.append(min(bb[2]-bb[0],16)+1); rows.append(g)
    o+='static const u8 W_%s[95] = { %s };\nstatic const u16 F_%s[95][16] = {\n%s };\n'%(n,', '.join(map(str,w)),n,',\n'.join('{ '+', '.join('0x%04X'%v for v in g)+' }' for g in rows))
    x=4
    for ch in 'The Quick BROWN Fox 0123456789 Jumps! (Lazy) Dog & Co. gjpqy':
        g=rows[ord(ch)-32]
        for y in range(16):
            for b in range(16):
                if g[y]>>(15-b)&1: im2.putpixel((x+b,10+k*24+y),0)
        x+=w[ord(ch)-32]
open('font.h','w').write(o)
