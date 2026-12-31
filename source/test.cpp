#include "rel.hpp"
#include <fstream>
#include <iterator>
int main(int c,char**v){ int ok=0,blank=0,dmg=0,bad=0; size_t words=0,un=0,rt=0; std::set<u32> uniq; std::map<u32,int> unk; FILE*g=fopen("all.s","w"),*gw=fopen("all.txt","w");
 for(int i=1;i<c;i++){ std::ifstream f(v[i],std::ios::binary);Bytes d((std::istreambuf_iterator<char>(f)),{});Rel r;std::string n=v[i];n=n.substr(n.rfind('/')+1);auto e=r.parse(d); if(!e.empty()){blank++;continue;}
  Bytes b=r.build(); if(b!=d){size_t k=0;while(k<b.size()&&k<d.size()&&b[k]==d[k])k++;printf("MISMATCH %s size %zu/%zu at %zx\n",n.c_str(),b.size(),d.size(),k);bad++;}
  if(!r.relocsOk){dmg++;printf("%s damaged: %s\n",n.c_str(),r.problem.c_str());} else ok++;
  Index x;x.build(r); for(auto&q:check(r))printf("%s check: %s\n",n.c_str(),q.c_str());
  if(r.relocsOk)for(size_t s=0;s<x.S.size();s++)if(x.S[s].exec&&x.S[s].size)for(u32 o=0;o+4<=x.S[s].size;o+=4){u32 w=x.w(s,o);words++; std::string t=ppc::disasm(w,0x4000000),er;u32 q=0; if(t[0]=='.'){if(w){un++;unk[w]++;}continue;} if(!ppc::assemble(t,0x4000000,q,er)||q!=w){if(rt++<10)printf("RT %08x %s -> %08x %s\n",w,t.c_str(),q,er.c_str());} uniq.insert(w);}
  if(n=="ft_mario.rel"||n=="st_heal.rel"||n=="sora_melee.rel"){printf("%s fn %zu cls %zu str %zu\n",n.c_str(),x.fn.size(),x.cls.size(),x.str.size());for(size_t k=0;k<x.cls.size();k+=x.cls.size()/12+1)printf("   %s vt %d+%x n%d\n",x.cls[k].name.substr(0,70).c_str(),x.cls[k].vsec,x.cls[k].vtab,x.cls[k].methods);for(size_t k=0;k<x.fn.size();k+=x.fn.size()/12+1)printf("   F %x %x %s\n",x.fn[k].off,x.fn[k].size,x.fn[k].name.c_str());}
  // structural edits
  if(r.relocsOk){Rel a=r;u32 ad;std::string E=a.setId(999);if(!E.empty())printf("%s\n",E.c_str());E=a.grow(1,100,ad);if(!E.empty())printf("grow %s\n",E.c_str());E=a.setReloc(27,{1,R_REL24,1,x.S[1].size,0x1234});if(!E.empty())printf("rel %s\n",E.c_str());E=a.setReloc(555,{1,R_REL24,1,x.S[1].size+4,0x1234});if(!E.empty())printf("rel %s\n",E.c_str());
   Bytes q=a.build();Rel z;auto pe=z.parse(q);auto ck=check(z);if(!pe.empty()||!ck.empty())printf("%s edited: %s %s\n",n.c_str(),pe.c_str(),ck.empty()?"":ck[0].c_str()); auto T=z.sections(); for(size_t s=0;s<T.size();s++){ if(T[s].bss||!T[s].size)continue; if(T[s].off%32!=x.S[s].off%32||memcmp(&q[T[s].off],&d[x.S[s].off],x.S[s].size)){printf("%s section moved wrong %zu\n",n.c_str(),s);bad++;}} size_t n1=0,n2=0;for(auto&m:r.imp)n1+=m.r.size();for(auto&m:z.imp)n2+=m.r.size();if(n2!=n1+2)printf("reloc count\n");
   Rel u=r;u.setId(999);u.setId(r.id());if(u.build()!=d)printf("id undo mismatch\n");}
 }
 // GNU as cross-check
 for(u32 w:uniq){std::string t=ppc::disasm(w,0x4000000);const ppc::Op*o=ppc::find(w);char l=o->ops.empty()?0:o->ops.back();if(l=='L'||l=='l'){size_t p=t.rfind("0x");long T=strtol(t.c_str()+p,0,16);t=t.substr(0,p)+fmt(".%+ld",T-0x4000000);}fprintf(g,"%s\n",t.c_str());fprintf(gw,"%08x %s\n",w,t.c_str());}
 printf("intact %d damaged %d blank/unreadable %d bad %d; words %zu unknown %zu (%zu uniq) roundtripfail %zu uniq %zu\n",ok,dmg,blank,bad,words,un,unk.size(),rt,uniq.size()); int k=0;for(auto&u:unk)if(k++<30)printf("%08x x%d\n",u.first,u.second); }
