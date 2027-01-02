# LZ4 blocks: unpacking has to be fast on an 8 MHz ST (see unlz4 in ../rt/px.s)
import os,re
def lz4(b):
    n=len(b); tab={}; best=[None]*n
    for i in range(n-3):
        k=b[i:i+4]; c=tab.setdefault(k,[]); m=(0,0)
        for j in reversed(c[-400:]):
            if i-j>65535: break
            l=4
            while i+l<n and b[j+l]==b[i+l]: l+=1
            if l>m[0]: m=(l,i-j)
            if l>600: break
        best[i]=m; c.append(i)
    # cheapest way from the end: cost[i] with literals counted as 1 byte
    cost=[0]*(n+1); ch=[0]*(n+1)
    for i in range(n-1,-1,-1):
        cost[i]=cost[i+1]+1; ch[i]=0; m=best[i] if i<n-3 else None
        if m and m[0]>=4:
            for l in {m[0],min(m[0],18),min(m[0],12),min(m[0],8),4,5,6}:
                if l<=m[0]:
                    q=cost[i+l]+3+(0 if l<19 else 1+(l-19)//255)
                    if q<cost[i]: cost[i]=q; ch[i]=l
    o=bytearray(); i=s=0
    def ext(v):
        while v>=255: o.append(255); v-=255
        o.append(v)
    while True:
        while i<n and not ch[i]: i+=1
        lit=i-s; l=ch[i] if i<n else 0; o.append(min(lit,15)<<4|(min(l-4,15) if l else 0))
        if lit>=15: ext(lit-15)
        o+=b[s:i]
        if not l: break
        d=best[i][1]; o+=bytes((d&255,d>>8))
        if l-4>=15: ext(l-19)
        i+=l; s=i
        if i>=n: o.append(0); break
    return bytes(o)
def un(b):
    o=bytearray(); i=0
    while i<len(b):
        t=b[i]; i+=1; l=t>>4
        if l==15:
            while True:
                x=b[i]; i+=1; l+=x
                if x<255: break
        o+=b[i:i+l]; i+=l
        if i>=len(b): break
        d=b[i]|b[i+1]<<8; i+=2; l=(t&15)+4
        if l==19:
            while True:
                x=b[i]; i+=1; l+=x
                if x<255: break
        for _ in range(l): o.append(o[-d])
    return bytes(o)
def put(f,name,d,x=''):
    z=lz4(d); assert un(z)==d; f.write('#define %sRAW %d\n%sstatic const u8 %sPK[%d] __attribute__((aligned(2))) = {'%(name,len(d),x,name,len(z))+''.join(('\n' if i%24==0 else '')+'%d,'%v for i,v in enumerate(z))+'\n};\n'); print(name,len(d),'packed',len(z))
m=open('../o/MENU.PRG','rb').read(); at=m.index(b'STDM-BOOT-MENU-3',28); assert m.find(b'STDM-BOOT-MENU-3',at+1)<0
with open('../src/menu.h','w') as f: f.write('/* the boot menu program, packed; made by menu/pack.py */\n'); put(f,'MENU',m,'#define MENUCFG %d /* where its settings are */\n'%at)
h='../src/sfont.h'; src=[os.path.join('sfont',x) for x in sorted(os.listdir('sfont'))]
if not os.path.exists(h) or max(map(os.path.getmtime,src+['pack.py']))>os.path.getmtime(h):
    with open(h,'w') as f:
        f.write('/* the letters in 4 shades, packed; made by menu/pack.py */\n')
        for a,n in (('SE','SERIF'),('CO','COMIC'),('RO','ROUND')):
            for k in ('16','32','12','12B'): put(f,a+k,open('sfont/sf_%s%s.bin'%(n,k),'rb').read())
