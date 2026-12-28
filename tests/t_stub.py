# Crunches made-up programs and runs their unpacker on an emulated 68000 (pip install unicorn).
# Usage: python3 t_stub.py FILE   (any 512 KB or larger file with real 68000 code, such as an EmuTOS image)
import struct,random,subprocess,glob,sys,time
from unicorn import *; from unicorn.m68k_const import *
random.seed(5)
def mkprg(t,d,s,rel,flags=0):
    b=bytearray(t+d)
    r=b''
    if rel:
        r=struct.pack('>I',rel[0]); a=rel[0]
        for x in rel[1:]:
            g=x-a
            while g>254: r+=b'\x01'; g-=254
            r+=bytes([g]); a=x
        r+=b'\0'
    else: r=bytes(4)
    return struct.pack('>HIIIIIIH',0x601a,len(t),len(d),s,0,0,flags,0)+bytes(b)+r
def parse(f):
    _,t,d,s,y,_,_,ab=struct.unpack('>HIIIIIIH',f[:28]); return t,d,s,y,ab
def load(f,base):
    t,d,s,y,ab=parse(f); im=bytearray(f[28:28+t+d]); q=28+t+d+y
    if not ab:
        o=struct.unpack('>I',f[q:q+4])[0]; q+=4
        while o:
            v=struct.unpack('>I',im[o:o+4])[0]; im[o:o+4]=struct.pack('>I',(v+base)&0xffffffff)
            while f[q]==1:o+=254;q+=1
            if f[q]==0:break
            o+=f[q];q+=1
    return bytes(im),t,d,s
def run(orig,packed,slack):
    bp=0x20000; tx=bp+256; pi,pt,pd,ps=load(packed,tx); oi,ot,od,os_=load(orig,tx)
    top=(tx+pt+pd+ps+slack+256)&~1
    uc=Uc(UC_ARCH_M68K,UC_MODE_BIG_ENDIAN); uc.ctl_set_cpu_model(UC_CPU_M68K_M68000); uc.mem_map(0,0x1000000)
    uc.mem_write(tx,b'\xAA'*(top-tx)); uc.mem_write(tx,pi); uc.mem_write(tx+pt+pd,bytes(ps))
    uc.mem_write(bp,struct.pack('>8I',bp,top,tx,pt,tx+pt,pd,tx+pt+pd,ps)); guard=bytes(random.randrange(256) for _ in range(512)); uc.mem_write(top,guard)
    sp=top-8; uc.mem_write(sp,struct.pack('>II',0xE00000,bp)); uc.reg_write(UC_M68K_REG_A7,sp)
    regs=[UC_M68K_REG_D0+i for i in range(8)]+[UC_M68K_REG_A0+i for i in range(7)]; vals=[random.getrandbits(32) for _ in regs]
    for r,v in zip(regs,vals):uc.reg_write(r,v)
    left=[0]
    def h(u,a,sz,x):
        if a==tx: left[0]+=1
        if left[0]==2:u.emu_stop()
    uc.hook_add(UC_HOOK_CODE,h,begin=tx,end=tx)
    uc.emu_start(tx,0,count=0)
    assert uc.mem_read(tx,ot+od)==oi,'image'
    assert not any(uc.mem_read(tx+ot+od,os_)),'bss'
    assert struct.unpack('>8I',uc.mem_read(bp,32))==(bp,top,tx,ot,tx+ot,od,tx+ot+od,os_),'basepage'
    assert uc.reg_read(UC_M68K_REG_A7)==sp and struct.unpack('>II',uc.mem_read(sp,8))==(0xE00000,bp),'stack'
    assert [uc.reg_read(r) for r in regs]==vals,'regs'; assert uc.mem_read(top,512)==guard,'guard'
def pk(p):
    open('out/o.prg','wb').write(p); r=subprocess.run(['./t_crunch','p','out/o.prg','out/p.prg'],capture_output=True,text=True); return r.returncode,r.stdout.strip()+r.stderr[-300:]
emu=open(sys.argv[1],'rb').read(); n=0
for k in range(60):
    tl=random.choice([2000,8000,40000,150000,300000])//2*2; o=random.randrange(0,max(1,len(emu)-tl))//2*2; src=emu[o:o+tl]
    if k%5==0: src=bytes(random.randrange(256) for _ in range(600))+bytes(tl)     # hard start, long zero run
    if k%5==1: src=emu[:tl//2*2]+bytes(random.randrange(256) for _ in range(3000))
    src=src[:len(src)//2*2]; cut=random.randrange(1,len(src)//2)*2; rel=sorted(random.sample(range(2,len(src)//4),min(len(src)//40,random.choice([0,1,50,3000])))) ; rel=[x*4 for x in rel]
    bss=random.choice([0,7,1000,250000]); p=mkprg(src[:cut],src[cut:],bss,rel); t=time.time(); c,m=pk(p)
    if c: print('  skip',len(p),m); continue
    assert 'differs' not in m and 'ERROR' not in m,m
    run(p,open('out/p.prg','rb').read(),random.choice([0,2000])); n+=1
    if k<12: print(m,'bss',bss,'rel',len(rel),'%.1fs'%(time.time()-t))
print('ran',n)
open('out/big.prg','wb').write(mkprg(emu[:250000],emu[250000:300000],20000,[x*4 for x in range(100,40000,7)]))
print(pk(open('out/big.prg','rb').read())); 
