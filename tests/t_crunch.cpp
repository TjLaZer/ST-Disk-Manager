#include "../src/crunch.h"
#include <fstream>
#include <iterator>
#include <cstdio>
#include <random>
int main(int c,char**v){ std::string m=v[1]; if(m=="p"||m=="u"){std::ifstream f(v[2],std::ios::binary);Bytes b((std::istreambuf_iterator<char>(f)),{});try{Bytes o=m=="p"?crunchProgram(b):uncrunchProgram(b);if(m=="p"){Bytes r=uncrunchProgram(o);if(!std::equal(r.begin()+28,r.end(),b.begin()+28+0)&&be32(&b[14])==0)printf("roundtrip differs ");}std::ofstream(v[3],std::ios::binary).write((char*)o.data(),o.size());printf("%zu -> %zu\n",b.size(),o.size());}catch(Err&e){printf("ERR %s\n",e.what());return 1;}}
 if(m=="f"){std::ifstream f(v[2],std::ios::binary);Bytes b((std::istreambuf_iterator<char>(f)),{});std::mt19937 r(3);for(int i=0;i<3000;i++){Bytes x=b;for(int k=0;k<4;k++){size_t q=r()%x.size();if(k&1)q=36+r()%28;if(q>=64&&q<450)q=460+r()%(x.size()-460);x[q]=r();}try{uncrunchProgram(x);}catch(Err&){}try{crunchProgram(x);}catch(Err&){}}puts("fuzz ok");}}
