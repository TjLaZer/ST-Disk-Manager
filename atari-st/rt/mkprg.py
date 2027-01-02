# ELF with --emit-relocs to a GEMDOS program - by TjLaZer 2026
import sys,struct
f=open(sys.argv[1],'rb').read(); sh=struct.unpack('>I',f[32:36])[0]; n,si=struct.unpack('>HH',f[48:52])
S=[struct.unpack('>10I',f[sh+i*40:sh+i*40+40]) for i in range(n)]; nm=lambda s:f[S[si][4]+s[0]:].split(b'\0')[0].decode()
sec={nm(s):s for s in S}; t,d,b=(sec.get(k) for k in('.text','.data','.bss')); T=f[t[4]:t[4]+t[5]]; dl=d[5] if d else 0; D=f[d[4]:d[4]+dl] if d else b''
tl=d[3] if d else (b[3] if b else len(T)); T=T.ljust(tl,b'\0'); bs=(b[3]+b[5]-tl-dl) if b else 0
if b: D=D.ljust(b[3]-tl,b'\0'); bs=b[5]
R=set()
for s in S:
    if s[1]==4 and nm(S[s[7]]) in('.text','.data'):
        for o in range(s[4],s[4]+s[5],12):
            a,i,_=struct.unpack('>IIi',f[o:o+12]); k=i&255
            if k==1: R.add(a)
            elif k in(4,5,0,11,12,21,22,2): assert k!=2 or 1
            else: sys.exit('relocation type %d'%k)
            if k==2: sys.exit('16-bit absolute relocation')
R=sorted(R); z=b'\0\0\0\0'
if R:
    z=bytearray(struct.pack('>I',R[0])); p=R[0]
    for a in R[1:]:
        g=a-p
        while g>254: z.append(1); g-=254
        z.append(g); p=a
    z.append(0)
open(sys.argv[2],'wb').write(struct.pack('>HIIIIIIH',0x601A,len(T),len(D),bs,0,0,1,0)+T+D+bytes(z)); print(sys.argv[2],'text',len(T),'data',len(D),'bss',bs)
