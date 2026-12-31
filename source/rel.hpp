// REL module model: parse, analyse, edit, rebuild. No Windows dependencies.
#pragma once
#include "ppc.hpp"
#include <algorithm>
#include <cstring>
#include <cstdarg>
#include <memory>
#include <functional>
#include <set>
#include <unordered_map>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef std::vector<u8> Bytes;
inline u32 rd32(const u8*p){return (u32)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
inline void wr32(u8*p,u32 v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
inline std::string fmt(const char*f,...){char b[1200];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);return b;}
enum{R_NONE=0,R_ADDR32=1,R_ADDR24=2,R_ADDR16=3,R_LO=4,R_HI=5,R_HA=6,R_ADDR14=7,R_REL24=10,R_REL14=11,R_DNOP=201,R_SECT=202,R_STOP=203};
inline std::string typeName(int t){switch(t){case 1:return "Pointer (ADDR32)";case 2:return "Absolute branch (ADDR24)";case 3:return "Half (ADDR16)";case 4:return "Low half (ADDR16_LO)";case 5:return "High half (ADDR16_HI)";case 6:return "High half (ADDR16_HA)";case 7:return "ADDR14";case 10:return "Branch (REL24)";case 11:return "Short branch (REL14)";}return fmt("Type %d",t);}
inline u32 typeWidth(int t){return (t>=3&&t<=6)?2:4;}
// Header field offsets
enum{H_ID=0,H_NEXT=4,H_PREV=8,H_NSEC=12,H_SECOFF=16,H_NAMEOFF=20,H_NAMESZ=24,H_VER=28,H_BSS=32,H_RELOFF=36,H_IMPOFF=40,H_IMPSZ=44,H_PSEC=48,H_ESEC=49,H_USEC=50,H_BSEC=51,H_PRO=52,H_EPI=56,H_UNR=60,H_ALIGN=64,H_BSSALIGN=68,H_FIX=72};
struct Reloc{u8 sec,type,tsec;u32 off,addend;};
struct Import{u32 module;std::vector<Reloc> r;};
struct Sect{u32 off=0,size=0;bool exec=false,bss=false;std::string kind;};
struct Rel{
  Bytes img;               // everything before the relocation stream (whole file when relocs are unreadable)
  std::vector<Import> imp;
  bool relocsOk=true; std::string problem;
  u32 h(int o)const{return rd32(&img[o]);}
  void seth(int o,u32 v){wr32(&img[o],v);}
  u32 id()const{return h(H_ID);}
  std::vector<Sect> sections()const{
    std::vector<Sect> s; u32 n=h(H_NSEC),o=h(H_SECOFF);
    for(u32 i=0;i<n;i++){Sect c;u32 a=rd32(&img[o+8*i]);c.off=a&~1u;c.exec=a&1;c.size=rd32(&img[o+8*i+4]);c.bss=c.size&&!c.off;s.push_back(c);}
    int lastData=-1; for(u32 i=0;i<n;i++)if(s[i].size&&!s[i].bss&&!s[i].exec)lastData=i;
    for(u32 i=0;i<n;i++){auto&c=s[i]; c.kind=!c.size?"Unused":c.bss?"Zeroed memory (bss)":c.exec?"Code":i==2?"Constructor list":i==3?"Destructor list":(i==4&&lastData>4)?"Constants":"Data";}
    return s; }
  // returns "" on success, else reason the file can't be opened at all
  std::string parse(const Bytes&d){
    problem="";relocsOk=true;imp.clear();
    if(d.size()<0x4C)return "The file is too small to be a REL module.";
    bool z=true;for(u8 b:d)if(b){z=false;break;} if(z)return "The file is blank: every byte is zero. It needs to be dumped again.";
    img=d; u32 v=h(H_VER),n=h(H_NSEC),so=h(H_SECOFF);
    if(v<1||v>3||n<1||n>255||so<0x40||(uint64_t)so+8ull*n>d.size())return "This is not a REL module, or its header is damaged.";
    if(v<3)return "This is a version "+std::to_string(v)+" REL. Only version 3 (used by these modules) is supported.";
    auto S=sections(); for(size_t i=0;i<S.size();i++)if(S[i].size&&!S[i].bss&&(uint64_t)S[i].off+S[i].size>d.size())return fmt("Section %d runs past the end of the file. The file is cut short.",(int)i);
    std::string e=parseRelocs(d,S); if(!e.empty()){relocsOk=false;problem=e;imp.clear();img=d;}
    return ""; }
  std::string parseRelocs(const Bytes&d,const std::vector<Sect>&S){
    u32 io=h(H_IMPOFF),is=h(H_IMPSZ),lo=h(H_RELOFF); size_t N=d.size();
    if((uint64_t)io+is>N||(is&7)||lo>N)return "The relocation table is outside the file.";
    if(!is){img.resize(N);return "";}
    u32 first=~0u;
    for(u32 k=0;k<is;k+=8){ Import m;m.module=rd32(&d[io+k]);u32 q=rd32(&d[io+k+4]); if(q<io+is||q>=N)return "The relocation data is blank or damaged."; first=std::min(first,q);
      int sec=-1;uint64_t off=0; for(;;){ if((uint64_t)q+8>N)return "The relocation data is cut short."; u32 dl=d[q]<<8|d[q+1];u8 t=d[q+2],s=d[q+3];u32 a=rd32(&d[q+4]);q+=8;
        if(t==R_STOP)break; if(t==R_SECT){sec=s;off=0;if(sec>=(int)S.size())return "A relocation names a section that doesn't exist.";continue;}
        off+=dl; if(t==R_DNOP||t==R_NONE)continue; if(sec<0||off+typeWidth(t)>S[sec].size)return "A relocation points outside its section."; m.r.push_back({(u8)sec,t,s,(u32)off,a}); }
      imp.push_back(m);}
    if(first!=lo)return "The relocation offset in the header doesn't match the import table.";
    img.assign(d.begin(),d.begin()+first); return ""; }
  Bytes build()const{
    if(!relocsOk||imp.empty())return img;
    Bytes o=img; u32 io=h(H_IMPOFF); wr32(&o[H_RELOFF],(u32)o.size()); u32 fix=0;
    auto put=[&](u32 dl,u8 t,u8 s,u32 a){o.push_back(dl>>8);o.push_back(dl);o.push_back(t);o.push_back(s);for(int i=24;i>=0;i-=8)o.push_back(a>>i);};
    for(size_t k=0;k<imp.size();k++){ auto&m=imp[k]; u32 at=(u32)o.size(); wr32(&o[io+8*k],m.module);wr32(&o[io+8*k+4],at); if(!fix&&(m.module==id()||m.module==0))fix=at;
      int sec=-1;u32 off=0; for(auto&r:m.r){ if(r.sec!=sec){sec=r.sec;off=0;put(0,R_SECT,sec,0);} u32 dl=r.off-off; while(dl>0xFFFF){put(0xFFFF,R_DNOP,0,0);dl-=0xFFFF;} put(dl,r.type,r.tsec,r.addend);off=r.off;}
      put(0,R_STOP,0,0);}
    wr32(&o[H_FIX],fix?fix:(u32)o.size()); return o; }
  // ---- edits (return "" or an error message)
  std::string setId(u32 n){ if(!n)return "0 is reserved for the main program (main.dol)."; if(n==id())return ""; for(auto&m:imp)if(m.module==n)return fmt("This module already links to module %u, so it can't use that ID itself.",n); for(auto&m:imp)if(m.module==id())m.module=n; seth(H_ID,n); if(imp.size())for(size_t k=0;k<imp.size();k++)wr32(&img[h(H_IMPOFF)+8*k],imp[k].module); return ""; }
  std::string grow(int i,u32 n,u32&added){
    auto S=sections(); if(i<0||i>=(int)S.size()||!S[i].size)return "Pick a section that is in use."; if(!n||n>0x1000000)return "Enter a size between 1 byte and 16 MB.";
    u32 so=h(H_SECOFF)+8*i; if(S[i].bss){n=(n+3)&~3u;added=n;wr32(&img[so+4],S[i].size+n);seth(H_BSS,h(H_BSS)+n);return "";}
    if(!relocsOk)return "This file's relocation data is damaged, so its sections can't be resized."; if(i==2||i==3)return "The constructor and destructor lists end at the first zero entry, so extra space there would not be used.";
    u32 al=std::max(32u,h(H_ALIGN)); n=(n+al-1)/al*al; added=n; u32 pos=S[i].off+S[i].size;
    for(size_t j=0;j<S.size();j++)if((int)j!=i&&S[j].size&&!S[j].bss&&S[j].off<pos&&S[j].off+S[j].size>pos)return "Sections overlap in this file, so it can't be resized safely.";
    if(imp.size()&&h(H_IMPOFF)<pos)return "The import table comes before this section, so it can't be resized safely.";
    img.insert(img.begin()+pos,n,0); wr32(&img[so+4],S[i].size+n);
    for(size_t j=0;j<S.size();j++)if((int)j!=i&&S[j].size&&!S[j].bss&&S[j].off>=pos){u32 q=h(H_SECOFF)+8*(u32)j;wr32(&img[q],rd32(&img[q])+n);}
    seth(H_IMPOFF,h(H_IMPOFF)+n);seth(H_RELOFF,h(H_RELOFF)+n);seth(H_FIX,h(H_FIX)+n); if(h(H_NAMEOFF)>=0x4C&&0)seth(H_NAMEOFF,0); return ""; }
  void removeReloc(int sec,u32 off){for(auto&m:imp)m.r.erase(std::remove_if(m.r.begin(),m.r.end(),[&](const Reloc&r){return r.sec==sec&&r.off==off;}),m.r.end());}
  std::string setReloc(u32 mod,Reloc r){
    if(!relocsOk)return "This file's relocation data is damaged, so links can't be edited.";
    auto S=sections(); if(r.sec>=S.size()||S[r.sec].bss||!S[r.sec].size||(uint64_t)r.off+typeWidth(r.type)>S[r.sec].size)return "That location is outside the section.";
    if((typeWidth(r.type)==4&&(r.off&3))||(r.off&1))return "The location isn't aligned for this link type.";
    if(mod==id()){ if(r.tsec>=S.size()||!S[r.tsec].size)return fmt("This module has no section %d.",r.tsec); if(r.addend>S[r.tsec].size)return "The target is past the end of its section."; }
    if(mod==0)r.tsec=0;
    for(auto&m:imp)for(auto&q:m.r)if(q.sec==r.sec&&q.off!=r.off&&q.off<r.off+typeWidth(r.type)&&r.off<q.off+typeWidth(q.type))return fmt("This would overlap the link at %d+0x%X.",q.sec,q.off);
    size_t k=0;while(k<imp.size()&&imp[k].module!=mod)k++;
    if(k==imp.size()){ // new module: add an import row, right before the relocation stream
      if(h(H_IMPOFF)+h(H_IMPSZ)!=img.size())return "There is no room to add a new module to the import table.";
      size_t at=0; while(at<imp.size()&&imp[at].module!=id()&&imp[at].module!=0)at++; if(mod==0)at=imp.size();
      img.insert(img.end(),8,0); seth(H_IMPSZ,h(H_IMPSZ)+8); imp.insert(imp.begin()+at,Import{mod,{}}); k=at;
      for(size_t j=0;j<imp.size();j++)wr32(&img[h(H_IMPOFF)+8*j],imp[j].module); }
    removeReloc(r.sec,r.off); auto&v=imp[k].r;
    v.insert(std::upper_bound(v.begin(),v.end(),r,[](const Reloc&a,const Reloc&b){return a.sec!=b.sec?a.sec<b.sec:a.off<b.off;}),r); return ""; }
};
struct Ref{int sec;u32 off;int type;};       // type 0 = direct branch
struct Func{int sec;u32 off,size;std::string name;};
struct Class{std::string name;int sec;u32 rtti;int vsec;u32 vtab;int methods;};
struct Str{int sec;u32 off,len,room;std::string s;};
struct XRef{u32 mod;u8 sec,type;u32 off;u8 tsec;u32 a;};   // a link coming from another module
typedef std::map<u32,std::vector<XRef>> XRefs;            // target module -> links into it
inline void collect(const Rel&r,XRefs&x){for(auto&m:r.imp)if(m.module&&m.module!=r.id())for(auto&q:m.r)x[m.module].push_back({r.id(),q.sec,q.type,q.off,q.tsec,q.addend});}
// main.dol helpers recognised from the way the modules call them
inline std::string dolName(u32 a){ if(a>=0x803F12EC&&a<=0x803F1330&&!(a&3))return fmt("_savegpr_%u",14+(a-0x803F12EC)/4); if(a>=0x803F1338&&a<=0x803F137C&&!(a&3))return fmt("_restgpr_%u",14+(a-0x803F1338)/4);
  switch(a){case 0x8000C8C8:return "operator_delete";case 0x8000C8B8:return "operator_new";case 0x803F0F44:return "__dynamic_cast";case 0x803F0CD4:return "__destroy_arr";case 0x803F0BDC:return "__construct_array";case 0x8000443C:return "memset";case 0x80004338:return "memcpy";case 0x803F89FC:return "sprintf";} return ""; }
inline std::function<std::string(u32,int,u32)>& extName(){static std::function<std::string(u32,int,u32)> f;return f;}   // "sora_melee:Class::method" or ""
struct Index{                                 // derived data for display
  struct RI{int imp;u32 i;};
  std::vector<Sect> S; std::unordered_map<uint64_t,RI> at; std::unordered_map<uint64_t,std::vector<Ref>> to;
  std::vector<Func> fn; std::vector<Class> cls; std::vector<Str> str; std::unordered_map<uint64_t,std::string> names; std::unordered_map<uint64_t,int> strAt; std::unordered_map<uint64_t,int> ext; const Rel*m=nullptr;
  static uint64_t K(int s,u32 o){return (uint64_t)s<<32|o;}
  const Reloc* rel(int s,u32 o,u32*mod=nullptr)const{auto i=at.find(K(s,o));if(i==at.end())return nullptr;if(mod)*mod=m->imp[i->second.imp].module;return &m->imp[i->second.imp].r[i->second.i];}
  const Reloc* relInsn(int s,u32 o,u32*mod=nullptr)const{auto r=rel(s,o,mod);return r?r:rel(s,o+2,mod);}
  u32 w(int s,u32 o)const{return rd32(&m->img[S[s].off+o]);}
  bool has(int s,u32 o,u32 n=4)const{return s>=0&&s<(int)S.size()&&S[s].size&&!S[s].bss&&(uint64_t)o+n<=S[s].size;}
  bool branch(int s,u32 o,u32&t)const{ if(relInsn(s,o))return false;u32 x=w(s,o),op=x>>26; if(op==18&&!(x&2)){t=o+((int32_t)((x&0x03FFFFFC)<<6)>>6);}else if(op==16&&!(x&2))t=o+(int16_t)(x&0xFFFC);else return false;return t<S[s].size;}
  void build(const Rel&r,const std::vector<XRef>*xr=nullptr){
    ext.clear();if(xr)for(auto&q:*xr)ext[K(q.tsec,q.a)]++;
    m=&r;S=r.sections();at.clear();to.clear();fn.clear();cls.clear();str.clear();names.clear();strAt.clear(); u32 self=r.id();
    size_t tot=0;for(auto&i:r.imp)tot+=i.r.size();at.reserve(tot*2);to.reserve(tot);
    for(int k=0;k<(int)r.imp.size();k++)for(u32 i=0;i<r.imp[k].r.size();i++){auto&q=r.imp[k].r[i];at[K(q.sec,q.off)]={k,i};if(r.imp[k].module==self)to[K(q.tsec,q.addend)].push_back({q.sec,q.off,q.type});}
    auto ptr=[&](int s,u32 o){auto i=to.find(K(s,o));if(i!=to.end())for(auto&q:i->second)if(q.type==R_ADDR32)return true;return false;};
    // strings
    for(int s=0;s<(int)S.size();s++)if(S[s].size&&!S[s].bss&&!S[s].exec){ const u8*p=&r.img[S[s].off];u32 n=S[s].size,i=0;
      while(i<n){u32 b=i;while(i<n&&(p[i]>=0x20&&p[i]<0x7F||p[i]=='\n'||p[i]=='\t'))i++; u32 l=i-b; if(i<n&&!p[i]&&(l>=4||(l>=2&&ptr(s,b)))){ bool rl=false;for(u32 q=b&~3u;q<b+l&&!rl&&l<8;q+=4)rl=at.count(K(s,q)); if(!rl){u32 e=i;while(e+1<n&&(e+1)%4&&!p[e+1]&&!to.count(K(s,e+1)))e++; strAt[K(s,b)]=(int)str.size();str.push_back({s,b,l,e-b,std::string((const char*)p+b,l)});} } i++; } }
    // classes: vtable[0] -> type info -> name string
    for(int s=0;s<(int)S.size();s++)if(S[s].size&&!S[s].bss&&!S[s].exec)for(u32 o=0;o+12<=S[s].size;o+=4){ u32 md; auto a=rel(s,o,&md); if(!a||md!=self||a->type!=1||!has(a->tsec,a->addend,8)||S[a->tsec].exec)continue;
      auto b=rel(a->tsec,a->addend,&md); if(!b||md!=self||b->type!=1)continue; auto si=strAt.find(K(b->tsec,b->addend)); if(si==strAt.end())continue; auto&nm=str[si->second].s; if(!(isalpha((unsigned char)nm[0])||nm[0]=='_'))continue; if(rel(s,o+4))continue;
      int c=0;for(u32 q=o+8;q+4<=S[s].size;q+=4){auto f=rel(s,q,&md);if(!f||f->type!=1)break; if(md==self&&(f->tsec>=S.size()||!S[f->tsec].exec))break; if(md!=self&&md!=0&&f->tsec!=1)break; if(c&&q!=o+8&&to.count(K(s,q)))break; c++; }
      if(!c)continue; cls.push_back({nm,a->tsec,a->addend,s,o,c}); }
    { std::unordered_map<uint64_t,int> many; for(auto&c:cls)many[K(c.sec,c.rtti)]++;
      for(auto&c:cls){ std::string sh=c.name;size_t lt=sh.find('<');if(lt!=std::string::npos)sh=sh.substr(0,lt)+"<>"; names.emplace(K(c.sec,c.rtti),sh+"::typeinfo"); if(many[K(c.sec,c.rtti)]>1)sh+=fmt("@%X",c.vtab); names.emplace(K(c.vsec,c.vtab),sh+"::vtable");
        for(int j=0;j<c.methods;j++){u32 md;auto f=rel(c.vsec,c.vtab+8+4*j,&md);if(md==self)names.emplace(K(f->tsec,f->addend),sh+fmt("::virtual_%02X",8+4*j));} } }
    { struct{int s,o;const char*n;}e[]={{H_PSEC,H_PRO,"_prolog"},{H_ESEC,H_EPI,"_epilog"},{H_USEC,H_UNR,"_unresolved"}}; for(auto&q:e)if(r.img[q.s])names[K(r.img[q.s],r.h(q.o))]=q.n; }
    // direct branches + functions
    for(int s=0;s<(int)S.size();s++)if(S[s].size&&S[s].exec){ std::set<u32> st; u32 n=S[s].size&~3u; auto prevEnd=[&](u32 o){while(o>=4&&w(s,o-4)==0)o-=4;if(!o)return true;u32 x=w(s,o-4);return x==0x4E800020||x==0x4E800420||((x>>26)==18&&!(x&1));};
      if(n&&w(s,0))st.insert(0);
      for(u32 o=0;o<n;o+=4){u32 t,x=w(s,o); if(branch(s,o,t)){to[K(s,t)].push_back({s,o,0}); if((x>>26)==18&&(x&1)&&x)st.insert(t);} if((x&0xFFFF8000)==0x94218000&&(o==0||prevEnd(o)))st.insert(o);}
      for(auto&q:r.imp)if(q.module==self)for(auto&a:q.r)if(a.tsec==s&&a.addend<n&&!(a.addend&3)){ if(a.type==R_REL24&&(w(a.sec,a.off)&1))st.insert(a.addend); else if(a.type==R_LO||names.count(K(s,a.addend)))st.insert(a.addend); }
      for(auto&q:names)if((int)(q.first>>32)==s&&(u32)q.first<n)st.insert((u32)q.first);
      if(xr)for(auto&q:*xr)if(q.tsec==s&&q.a<n&&!(q.a&3)&&(q.type==R_REL24||q.type==R_LO||q.type==R_ADDR32))st.insert(q.a);
      std::vector<u32> v(st.begin(),st.end()); for(size_t i=0;i<v.size();i++){u32 e=i+1<v.size()?v[i+1]:n;while(e>v[i]+4&&w(s,e-4)==0)e-=4; auto k=names.find(K(s,v[i])); std::string nm=k==names.end()?fmt("sub_%X",v[i]):k->second; if(k==names.end())names[K(s,v[i])]=nm; fn.push_back({s,v[i],e-v[i],nm});} }
  }
  const Func* func(int s,u32 o)const{auto i=std::upper_bound(fn.begin(),fn.end(),K(s,o),[](uint64_t k,const Func&f){return k<K(f.sec,f.off);});if(i==fn.begin())return nullptr;--i;return i->sec==s?&*i:nullptr;}
  std::string where(int s,u32 o)const{auto n=names.find(K(s,o));if(n!=names.end())return n->second; if(s<(int)S.size()&&S[s].exec){auto f=func(s,o);if(f&&o<f->off+f->size)return f->name+fmt("+0x%X",o-f->off);} return fmt("%d+0x%X",s,o);}
};
// Link text: "5+0x120" (this module), "27:1+0x120" (other module), "main:0x80012345"
inline std::string linkText(u32 self,u32 mod,int s,u32 a){return mod==0?fmt("main:0x%08X",a):mod==self?fmt("%d+0x%X",s,a):fmt("%u:%d+0x%X",mod,s,a);}
inline bool parseLink(std::string t,u32 self,u32&mod,int&s,u32&a){ t.erase(std::remove_if(t.begin(),t.end(),[](char c){return isspace((unsigned char)c);}),t.end()); size_t c=t.find(':'); int64_t v; mod=self; if(c!=std::string::npos){std::string p=t.substr(0,c);t=t.substr(c+1); if(p=="main"||p=="0"){if(!ppc::num(t,v)||v<0)return false;mod=0;s=0;a=(u32)v;return true;} if(!ppc::num(p,v)||v<=0)return false;mod=(u32)v;}
  size_t p=t.find('+'); if(p==std::string::npos)return false; if(!ppc::num(t.substr(0,p),v)||v<0||v>255)return false;s=(int)v; if(!ppc::num(t.substr(p+1),v)||v<0)return false;a=(u32)v;return true; }
inline std::vector<std::string> check(const Rel&r){ std::vector<std::string> o; auto S=r.sections(); if(!r.relocsOk)o.push_back("Relocations: "+r.problem);
  struct{int s,f;const char*n;}e[]={{H_PSEC,H_PRO,"start"},{H_ESEC,H_EPI,"exit"},{H_USEC,H_UNR,"unresolved-call"}}; for(auto&q:e){int s=r.img[q.s];if(s&&(s>=(int)S.size()||!S[s].exec||r.h(q.f)>=S[s].size||(r.h(q.f)&3)))o.push_back(fmt("The %s function doesn't point to code.",q.n));}
  u32 b=0;for(auto&s:S)if(s.bss)b+=s.size; if(b!=r.h(H_BSS))o.push_back("The header's zeroed-memory size doesn't match the section table.");
  if(r.relocsOk){size_t bad=0;for(auto&m:r.imp)for(auto&q:m.r)if(m.module==r.id()&&(q.tsec>=S.size()||!S[q.tsec].size||q.addend>S[q.tsec].size))bad++; if(bad)o.push_back(fmt("%u links point outside this module's sections.",(unsigned)bad));
    for(auto&m:r.imp)for(auto&q:m.r)if(q.type!=1&&q.type!=2&&q.type!=3&&q.type!=4&&q.type!=5&&q.type!=6&&q.type!=7&&q.type!=10&&q.type!=11){o.push_back("There is an unknown link type.");goto done;} done:; Rel t; Bytes d=r.build(); if(!t.parse(d).empty()||!t.relocsOk||t.build()!=d)o.push_back("The rebuilt file doesn't read back correctly.");}
  return o; }
