#include "../src/disk.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
#include <cstring>
static Bytes slurp(std::string p){std::ifstream f(p,std::ios::binary);return Bytes((std::istreambuf_iterator<char>(f)),{});}
static void dump(std::string p,const Bytes&b){std::ofstream f(p,std::ios::binary);f.write((const char*)b.data(),b.size());}
#define CHECK(x) do{ if(!(x)){printf("FAIL line %d: %s\n",__LINE__,#x);fails++;} }while(0)
int fails=0;
template<class F> bool throws(F f){try{f();}catch(Err&){return true;}return false;}
int main(int argc,char**argv){
  std::string dir=argv[1]; std::mt19937 rng(7);
  for(Geometry g: {Geometry{80,1,9},{80,1,10},{80,2,9},{80,2,10},{82,2,10},{80,2,11},{82,2,11},{80,2,18}}){
    Disk d=Disk::format(g,"TEST DISK"); CHECK(d.label()=="TEST DISK"); CHECK(!d.bootExecutable());
    uint32_t free0=d.freeBytes(); unsigned sub=d.mkdir(0,"AUTO",0x5a21,0); unsigned s2=d.mkdir(sub,"DEEP.DIR",0x5a21,0);
    std::map<std::pair<unsigned,std::string>,Bytes> m;
    for(int i=0;i<600;i++){ unsigned where[]={0,sub,s2}; unsigned w=where[rng()%3];
      std::string n="F"+std::to_string(rng()%60)+".DAT"; Bytes b(rng()%9000); for(auto&c:b)c=rng();
      if(rng()%3){ if(throws([&]{d.write(w,n,b,0x5a21,0x6000);}))continue; m[{w,n}]=b;}
      else {DirEnt e; bool f=d.find(w,n,e); CHECK(f==(m.count({w,n})>0)); if(f){d.remove(e);m.erase({w,n});}}}
    for(auto&[k,v]:m){DirEnt e;CHECK(d.find(k.first,k.second,e));CHECK(d.read(e)==v);}
    auto r=d.check(); CHECK(r.problems==0);
    Bytes a=d.saveMSA(); Disk q; q.load(a,"MSA"); CHECK(q.img==d.img); CHECK(q.geo.spt==g.spt&&q.geo.sides==g.sides&&q.geo.tracks==g.tracks);
    Disk q2; q2.load(d.saveST(),"ST"); CHECK(q2.geo.spt==g.spt&&q2.geo.tracks==g.tracks&&q2.dos);
    dump(dir+"/t"+std::to_string(g.tracks)+"_"+std::to_string(g.sides)+"_"+std::to_string(g.spt)+".st",d.img);
    // rebuild on a big disk keeps everything
    Disk z=d.rebuild({80,2,18}); std::map<std::string,Bytes> A,B; d.walk(0,"",[&](const std::string&p,const DirEnt&e){A[p]=d.read(e);}); z.walk(0,"",[&](const std::string&p,const DirEnt&e){B[p]=z.read(e);}); CHECK(A==B); CHECK(z.check().problems==0);
    // disk full leaves the image untouched
    Bytes before=d.img; CHECK(throws([&]{d.write(0,"BIG.DAT",Bytes(2000000),0,0);})); CHECK(d.img==before);
    // delete everything => all space back
    DirEnt e; for(auto x:d.list(0)) d.remove(x); CHECK(d.freeBytes()==free0);
    // undelete
    d.write(0,"HELLO.TXT",Bytes(5000,'x'),0,0); d.find(0,"HELLO.TXT",e); d.remove(e); auto del=d.listDeleted(0); bool ok=false; for(auto&x:del) if(x.name=="?ELLO.TXT"){d.undelete(0,x,'H');ok=true;} CHECK(ok); CHECK(d.find(0,"HELLO.TXT",e)&&d.read(e)==Bytes(5000,'x'));
    // move folder, loop guard, rename
    unsigned a1=d.mkdir(0,"A",0,0),b1=d.mkdir(a1,"B",0,0); d.find(0,"A",e); CHECK(throws([&]{d.move(e,b1);})); DirEnt h; d.find(0,"HELLO.TXT",h); d.move(h,b1); CHECK(d.find(b1,"HELLO.TXT",h)); d.rename(b1,h,"BYE.TXT"); CHECK(d.find(b1,"BYE.TXT",h)); CHECK(d.check().problems==0);
    d.setBootMessage("HELLO\nWORLD",true,true,7,0x777); CHECK(d.bootExecutable()); CHECK(d.dos); d.mount(); CHECK(d.dos&&!d.guessed); d.setBootExecutable(false); CHECK(!d.bootExecutable()); d.setBootExecutable(true); CHECK(d.bootExecutable());
  }
  // broken BPB fallback
  Disk d=Disk::format({80,2,9},""); d.write(0,"X.PRG",Bytes(10),0,0); memset(&d.img[0],0x55,512); Disk g; g.load(d.img,"ST"); DirEnt e; CHECK(g.dos&&g.guessed&&g.find(0,"X.PRG",e));
  // synthetic STX
  { Disk s=Disk::format({80,2,9},"STX"); s.write(0,"GAME.PRG",Bytes(30000,3),0,0); Bytes x(16); memcpy(&x[0],"RSY\0\3\0",6); x[10]=160;
    for(int t=0;t<80;t++)for(int h=0;h<2;h++){ bool desc=t%2; uint32_t rec=16+(desc?9*16:0)+4608; size_t p=x.size(); x.resize(p+rec); wle32(&x[p],rec); wle16(&x[p+8],9); wle16(&x[p+10],desc?1:0); x[p+14]=t|h<<7;
      const uint8_t*src=&s.img[(t*2+h)*4608]; uint8_t*q=&x[p+16]; if(desc)for(int i=0;i<9;i++){uint8_t*k=q+i*16; int sn=(i*2)%9+1; wle32(k,i*512);k[8]=t;k[9]=h;k[10]=sn;k[11]=2;memcpy(q+144+i*512,src+(sn-1)*512,512);} else memcpy(q,src,4608);}
    Disk y;y.load(x,"STX");CHECK(y.img==s.img); CHECK(y.note.find("protection")==std::string::npos); }
  // fuzz: damaged input must raise an error or load, never crash
  for(int i=0;i<4000;i++){ Disk s=Disk::format({80,1,9},"F"); if(i%4==0){unsigned c=s.mkdir(0,"D",0,0); s.write(c,"A.B",Bytes(3000),0,0);} Bytes b=i%2?s.saveMSA():s.saveST(); for(int k=0;k<20;k++) b[rng()%(k<10?600:std::min<size_t>(b.size(),12000))]=rng(); if(i%7==0&&b.size()>9000)b.resize(9000);
    try{Disk y;y.load(b,i%2?"MSA":"ST"); y.check(); y.walk(0,"",[&](const std::string&,const DirEnt&e){try{y.read(e);}catch(Err&){}}); y.listDeleted(0); if(y.dos){y.repair(); try{y.write(0,"N.N",Bytes(5000),0,0);}catch(Err&){} for(auto&e:y.list(0)){y.remove(e);} } }catch(Err&){} }
  if(argc>2){ // interop
    Disk m;m.load(slurp(argv[2]),"ST"); m.walk(0,"",[&](const std::string&p,const DirEnt&e){printf("%s %u\n",p.c_str(),e.size);}); printf("label %s free %u problems %d\n",m.label().c_str(),m.freeBytes(),m.check().problems); }
  printf("%d failures\n",fails);return fails;}
