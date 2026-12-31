// PowerPC 750CL (Broadway) disassembler + assembler driven by one shared table.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <cstdio>
#include <cstdlib>
#include <cctype>
namespace ppc {
typedef uint32_t u32; typedef int32_t s32;
struct Op { std::string name; u32 mask, val; std::string ops; int special; };
enum { SP_NONE, SP_SB, SP_SLWI, SP_SRWI, SP_CR3, SP_ROT };
inline u32 OPC(u32 o){return o<<26;}
inline std::vector<Op>& table(){
  static std::vector<Op> t; if(!t.empty()) return t;
  auto a=[&](const char*n,u32 m,u32 v,const char*o,int s=0){t.push_back({n,m,v,o,s});};
  const u32 DM=31u<<21,AM=31u<<16,BM=31u<<11,CM=31u<<6,OM=63u<<26;
  auto rc=[&](const char*n,u32 m,u32 v,const char*o,int s=0){a(n,m|1,v,o,s);a((std::string(n)+".").c_str(),m|1,v|1,o,s);};
  auto x=[&](const char*n,u32 op,u32 xo,u32 zero,const char*o,bool r,int s=0){
    u32 m=OM|0x7FE|zero,v=OPC(op)|(xo<<1); if(r) rc(n,m,v,o,s); else a(n,m|1,v,o,s);};
  auto xo=[&](const char*n,u32 c,u32 zero,const char*o,bool oe){
    u32 m=OM|0x7FE|zero,v=OPC(31)|(c<<1); rc(n,m,v,o); if(oe) rc((std::string(n)+"o").c_str(),m,v|0x400,o);};
  // --- shorthand forms first
  a("nop",0xFFFFFFFF,0x60000000,"");
  a("li",OM|AM,OPC(14),"d,i"); a("lis",OM|AM,OPC(15),"d,v");
  a("blr",~0u,0x4E800020,""); a("blrl",~0u,0x4E800021,""); a("bctr",~0u,0x4E800420,""); a("bctrl",~0u,0x4E800421,"");
  a("trap",~0u,0x7FE00008,"");
  { const char*c1[4]={"blt","bgt","beq","bso"},*c0[4]={"bge","ble","bne","bns"};
    for(int k=0;k<2;k++) for(int i=0;i<4;i++){ std::string n=k?c1[i]:c0[i]; u32 bo=k?12:4;
      u32 v=(bo<<21)|(i<<16), m=OM|DM|(3u<<16);
      a((n).c_str(),m|3,OPC(16)|v,"?,l"); a((n+"l").c_str(),m|3,OPC(16)|v|1,"?,l");
      for(int L=0;L<2;L++){ a((n+(L?"lrl":"lr")).c_str(),m|BM|0x7FF,OPC(19)|v|(16<<1)|L,"?");
        a((n+(L?"ctrl":"ctr")).c_str(),m|BM|0x7FF,OPC(19)|v|(528<<1)|L,"?"); } } }
  a("bdnz",OM|DM|AM|3,OPC(16)|(16u<<21),"l"); a("bdz",OM|DM|AM|3,OPC(16)|(18u<<21),"l");
  a("bdnzlr",~0u,OPC(19)|(16u<<21)|32,""); 
  { struct{const char*n;u32 s;}sp[]={{"xer",1},{"lr",8},{"ctr",9},{"srr0",26},{"srr1",27},{"dsisr",18},{"dar",19},{"dec",22}};
    for(auto&s:sp){u32 e=((s.s&31)<<16)|((s.s>>5)<<11); a((std::string("mf")+s.n).c_str(),OM|AM|BM|0x7FF,OPC(31)|e|(339<<1),"d");
      a((std::string("mt")+s.n).c_str(),OM|AM|BM|0x7FF,OPC(31)|e|(467<<1),"d");} }
  x("mr",31,444,0,"a,d",true,SP_SB); x("not",31,124,0,"a,d",true,SP_SB);
  a("crclr",OM|0x7FF,OPC(19)|(193<<1),"y",SP_CR3); a("crset",OM|0x7FF,OPC(19)|(289<<1),"y",SP_CR3);
  rc("slwi",OM|(31u<<6),OPC(21),"a,d,h",SP_SLWI); rc("srwi",OM|(31u<<1),OPC(21)|(31u<<1),"a,d,H",SP_SRWI);
  rc("clrlwi",OM|BM|(31u<<1),OPC(21)|(31u<<1),"a,d,M"); rc("rotlwi",OM|(31u<<6)|(31u<<1),OPC(21)|(31u<<1),"a,d,h");
  const u32 LB=3u<<21;
  a("cmpwi",OM|LB,OPC(11),"?c,a,i"); a("cmplwi",OM|LB,OPC(10),"?c,a,u");
  a("cmpw",OM|LB|0x7FF,OPC(31),"?c,a,b"); a("cmplw",OM|LB|0x7FF,OPC(31)|(32<<1),"?c,a,b");
  // --- D-form
  a("twi",OM,OPC(3),"t,a,i"); a("mulli",OM,OPC(7),"d,a,i"); a("subfic",OM,OPC(8),"d,a,i");
  a("addic",OM,OPC(12),"d,a,i"); a("addic.",OM,OPC(13),"d,a,i"); a("addi",OM,OPC(14),"d,a,i"); a("addis",OM,OPC(15),"d,a,v");
  a("ori",OM,OPC(24),"a,d,u"); a("oris",OM,OPC(25),"a,d,u"); a("xori",OM,OPC(26),"a,d,u"); a("xoris",OM,OPC(27),"a,d,u");
  a("andi.",OM,OPC(28),"a,d,u"); a("andis.",OM,OPC(29),"a,d,u");
  { const char*n[]={"lwz","lwzu","lbz","lbzu","stw","stwu","stb","stbu","lhz","lhzu","lha","lhau","sth","sthu","lmw","stmw"};
    for(int i=0;i<16;i++) a(n[i],OM,OPC(32+i),"d,m");
    const char*f[]={"lfs","lfsu","lfd","lfdu","stfs","stfsu","stfd","stfdu"}; for(int i=0;i<8;i++) a(f[i],OM,OPC(48+i),"D,m"); }
  // --- branches
  a("b",OM|3,OPC(18),"L"); a("bl",OM|3,OPC(18)|1,"L"); a("ba",OM|3,OPC(18)|2,"P"); a("bla",OM|3,OPC(18)|3,"P");
  a("bc",OM|3,OPC(16),"t,x,l"); a("bcl",OM|3,OPC(16)|1,"t,x,l");
  a("bclr",OM|BM|0x7FF,OPC(19)|32,"t,x"); a("bclrl",OM|BM|0x7FF,OPC(19)|33,"t,x");
  a("bcctr",OM|BM|0x7FF,OPC(19)|1056,"t,x"); a("bcctrl",OM|BM|0x7FF,OPC(19)|1057,"t,x");
  a("sc",~0u,0x44000002,""); a("rfi",~0u,0x4C000064,""); a("isync",~0u,0x4C00012C,"");
  a("mcrf",OM|LB|(3u<<16)|BM|0x7FF,OPC(19),"c,k");
  { struct{const char*n;u32 c;}c[]={{"crnor",33},{"crandc",129},{"crxor",193},{"crnand",225},{"crand",257},{"creqv",289},{"crorc",417},{"cror",449}};
    for(auto&q:c) x(q.n,19,q.c,0,"y,x,z",false); }
  // --- rotates
  rc("rlwimi",OM,OPC(20),"a,d,h,M,E"); rc("rlwinm",OM,OPC(21),"a,d,h,M,E"); rc("rlwnm",OM,OPC(23),"a,d,b,M,E");
  // --- integer arithmetic
  xo("subfc",8,0,"d,a,b",1); xo("addc",10,0,"d,a,b",1); xo("mulhwu",11,0,"d,a,b",0); xo("subf",40,0,"d,a,b",1);
  xo("mulhw",75,0,"d,a,b",0); xo("neg",104,BM,"d,a",1); xo("subfe",136,0,"d,a,b",1); xo("adde",138,0,"d,a,b",1);
  xo("subfze",200,BM,"d,a",1); xo("addze",202,BM,"d,a",1); xo("subfme",232,BM,"d,a",1); xo("addme",234,BM,"d,a",1);
  xo("mullw",235,0,"d,a,b",1); xo("add",266,0,"d,a,b",1); xo("divwu",459,0,"d,a,b",1); xo("divw",491,0,"d,a,b",1);
  // --- logical
  { struct{const char*n;u32 c;}c[]={{"slw",24},{"and",28},{"andc",60},{"nor",124},{"eqv",284},{"xor",316},{"orc",412},{"or",444},{"nand",476},{"srw",536},{"sraw",792}};
    for(auto&q:c) x(q.n,31,q.c,0,"a,d,b",true); }
  x("srawi",31,824,0,"a,d,h",true); x("cntlzw",31,26,BM,"a,d",true); x("extsh",31,922,BM,"a,d",true); x("extsb",31,954,BM,"a,d",true);
  // --- indexed load/store
  { struct{const char*n;u32 c;}c[]={{"lwzx",23},{"lwzux",55},{"lbzx",87},{"lbzux",119},{"stwx",151},{"stwux",183},{"stbx",215},{"stbux",247},{"lhzx",279},{"lhzux",311},{"lhax",343},{"lhaux",375},{"sthx",407},{"sthux",439},{"lwbrx",534},{"stwbrx",662},{"lhbrx",790},{"sthbrx",918},{"lwarx",20},{"lswx",533},{"stswx",661},{"eciwx",310},{"ecowx",438}};
    for(auto&q:c) x(q.n,31,q.c,0,"d,a,b",false);
    a("stwcx.",OM|0x7FF,OPC(31)|(150<<1)|1,"d,a,b"); x("lswi",31,597,0,"d,a,n",false); x("stswi",31,725,0,"d,a,n",false);
    struct{const char*n;u32 c;}f[]={{"lfsx",535},{"lfsux",567},{"lfdx",599},{"lfdux",631},{"stfsx",663},{"stfsux",695},{"stfdx",727},{"stfdux",759},{"stfiwx",983}};
    for(auto&q:f) x(q.n,31,q.c,0,"D,a,b",false); }
  // --- system
  x("tw",31,4,0,"t,a,b",false); x("mfcr",31,19,AM|BM,"d",false); a("mtcrf",OM|(1u<<20)|0xFFF,OPC(31)|(144<<1),"K,d");
  x("mfmsr",31,83,AM|BM,"d",false); x("mtmsr",31,146,AM|BM,"d",false); x("mfspr",31,339,0,"d,p",false); x("mtspr",31,467,0,"p,d",false);
  x("mftb",31,371,0,"d,p",false); a("mtsr",OM|(1u<<20)|BM|0x7FF,OPC(31)|(210<<1),"r,d"); a("mfsr",OM|(1u<<20)|BM|0x7FF,OPC(31)|(595<<1),"d,r");
  x("mtsrin",31,242,AM,"d,b",false); x("mfsrin",31,659,AM,"d,b",false); a("mcrxr",OM|LB|AM|BM|0x7FF,OPC(31)|(512<<1),"c");
  { struct{const char*n;u32 c;}c[]={{"dcbst",54},{"dcbf",86},{"dcbtst",246},{"dcbt",278},{"dcbi",470},{"icbi",982},{"dcbz",1014}};
    for(auto&q:c) x(q.n,31,q.c,DM,"a,b",false); a("dcbz_l",OM|DM|0x7FF,OPC(4)|(1014<<1),"a,b"); }
  x("tlbie",31,306,DM|AM,"b",false); x("tlbsync",31,566,DM|AM|BM,"",false); x("sync",31,598,DM|AM|BM,"",false); x("eieio",31,854,DM|AM|BM,"",false);
  // --- floating point
  auto af=[&](const char*n,u32 op,u32 xo5,u32 zero,const char*o){rc(n,OM|0x3E|zero,OPC(op)|(xo5<<1),o);};
  for(int s=0;s<2;s++){ u32 op=s?59:63; auto N=[&](const char*n){static std::string q;q=std::string(n)+(s?"s":"");return q.c_str();};
    af(N("fdiv"),op,18,CM,"D,A,B"); af(N("fsub"),op,20,CM,"D,A,B"); af(N("fadd"),op,21,CM,"D,A,B"); af(N("fmul"),op,25,BM,"D,A,C");
    af(N("fmsub"),op,28,0,"D,A,C,B"); af(N("fmadd"),op,29,0,"D,A,C,B"); af(N("fnmsub"),op,30,0,"D,A,C,B"); af(N("fnmadd"),op,31,0,"D,A,C,B"); }
  af("fsel",63,23,0,"D,A,C,B"); af("fres",59,24,AM|CM,"D,B"); af("frsqrte",63,26,AM|CM,"D,B");
  a("fcmpu",OM|LB|0x7FF,OPC(63),"c,A,B"); a("fcmpo",OM|LB|0x7FF,OPC(63)|(32<<1),"c,A,B");
  x("frsp",63,12,AM,"D,B",true); x("fctiw",63,14,AM,"D,B",true); x("fctiwz",63,15,AM,"D,B",true); x("fneg",63,40,AM,"D,B",true);
  x("fmr",63,72,AM,"D,B",true); x("fnabs",63,136,AM,"D,B",true); x("fabs",63,264,AM,"D,B",true);
  x("mtfsb1",63,38,AM|BM,"y",true); x("mtfsb0",63,70,AM|BM,"y",true); x("mffs",63,583,AM|BM,"D",true);
  rc("mtfsf",OM|(1u<<25)|(1u<<16)|0x7FE,OPC(63)|(711<<1),"F,B"); rc("mtfsfi",OM|LB|AM|(1u<<11)|0x7FE,OPC(63)|(134<<1),"c,I");
  a("mcrfs",OM|LB|(3u<<16)|BM|0x7FF,OPC(63)|(64<<1),"c,k");
  // --- paired singles
  a("psq_l",OM,OPC(56),"D,q,W,g"); a("psq_lu",OM,OPC(57),"D,q,W,g"); a("psq_st",OM,OPC(60),"D,q,W,g"); a("psq_stu",OM,OPC(61),"D,q,W,g");
  { struct{const char*n;u32 c;}c[]={{"psq_lx",6},{"psq_stx",7},{"psq_lux",38},{"psq_stux",39}}; for(auto&q:c) a(q.n,OM|0x7F,OPC(4)|(q.c<<1),"D,a,b,w,G"); }
  af("ps_sum0",4,10,0,"D,A,C,B"); af("ps_sum1",4,11,0,"D,A,C,B"); af("ps_muls0",4,12,BM,"D,A,C"); af("ps_muls1",4,13,BM,"D,A,C");
  af("ps_madds0",4,14,0,"D,A,C,B"); af("ps_madds1",4,15,0,"D,A,C,B"); af("ps_div",4,18,CM,"D,A,B"); af("ps_sub",4,20,CM,"D,A,B");
  af("ps_add",4,21,CM,"D,A,B"); af("ps_sel",4,23,0,"D,A,C,B"); af("ps_res",4,24,AM|CM,"D,B"); af("ps_mul",4,25,BM,"D,A,C");
  af("ps_rsqrte",4,26,AM|CM,"D,B"); af("ps_msub",4,28,0,"D,A,C,B"); af("ps_madd",4,29,0,"D,A,C,B"); af("ps_nmsub",4,30,0,"D,A,C,B"); af("ps_nmadd",4,31,0,"D,A,C,B");
  a("ps_cmpu0",OM|LB|0x7FF,OPC(4),"c,A,B"); a("ps_cmpo0",OM|LB|0x7FF,OPC(4)|64,"c,A,B"); a("ps_cmpu1",OM|LB|0x7FF,OPC(4)|128,"c,A,B"); a("ps_cmpo1",OM|LB|0x7FF,OPC(4)|192,"c,A,B");
  x("ps_neg",4,40,AM,"D,B",true); x("ps_mr",4,72,AM,"D,B",true); x("ps_nabs",4,136,AM,"D,B",true); x("ps_abs",4,264,AM,"D,B",true);
  x("ps_merge00",4,528,0,"D,A,B",true); x("ps_merge01",4,560,0,"D,A,B",true); x("ps_merge10",4,592,0,"D,A,B",true); x("ps_merge11",4,624,0,"D,A,B",true);
  return t;
}
inline bool special(const Op&o,u32 w){
  u32 S=(w>>21)&31,A=(w>>16)&31,B=(w>>11)&31,MB=(w>>6)&31,ME=(w>>1)&31;
  switch(o.special){case SP_SB:return S==B; case SP_SLWI:return B&&ME==31-B; case SP_SRWI:return MB&&B==32-MB; case SP_CR3:return S==A&&A==B;}
  return true;
}
inline std::string hexs(s32 v){char b[24]; if(v<0) snprintf(b,24,"-0x%X",(unsigned)-(int64_t)v); else if(v<10) snprintf(b,24,"%d",v); else snprintf(b,24,"0x%X",v); return b;}
inline std::vector<std::vector<const Op*>>& buckets(){ static std::vector<std::vector<const Op*>> b; if(b.empty()){b.resize(64); for(auto&o:table()) b[o.val>>26].push_back(&o);} return b; }
inline const Op* find(u32 w){ for(auto o:buckets()[w>>26]) if((w&o->mask)==o->val&&special(*o,w)) return o; return nullptr; }
// link: text to show instead of the immediate / displacement / branch target (relocated operand)
inline std::string disasm(u32 w,u32 pc,const std::string&link=""){
  const Op*o=find(w); char b[64]; if(!o){snprintf(b,64,".long 0x%08X",w);return b;}
  std::string r; bool first=true;
  auto put=[&](const std::string&s){ r+=first?"":", "; r+=s; first=false; };
  auto R=[&](int sh,const char*p){ snprintf(b,64,"%s%u",p,(w>>sh)&31); put(b); };
  auto N=[&](u32 v){snprintf(b,64,"%u",v);put(b);};
  for(size_t i=0;i<o->ops.size();i++){ char c=o->ops[i]; s32 im=(int16_t)w;
    switch(c){ case ',':break;
      case 'd':R(21,"r");break; case 'a':R(16,"r");break; case 'b':R(11,"r");break;
      case 'D':R(21,"f");break; case 'A':R(16,"f");break; case 'B':R(11,"f");break; case 'C':R(6,"f");break;
      case 'i':put(link.empty()?hexs(im):link);break; case 'u':case 'v':put(link.empty()?hexs(w&0xFFFF):link);break;
      case 'm':snprintf(b,64,"(r%u)",(w>>16)&31);{std::string q=b;put((link.empty()?hexs(im):link)+q);}break;
      case 'q':{s32 d=w&0xFFF; if(d&0x800)d-=0x1000; snprintf(b,64,"(r%u)",(w>>16)&31);std::string q=b;put(hexs(d)+q);}break;
      case 'W':N((w>>15)&1);break; case 'g':N((w>>12)&7);break; case 'w':N((w>>10)&1);break; case 'G':N((w>>7)&7);break;
      case '?':{ u32 cr=(o->ops.size()>1&&o->ops[1]=='c')?(w>>23)&7:(w>>18)&7; if(cr){snprintf(b,64,"cr%u",cr);put(b);} if(o->ops.size()>1&&o->ops[1]=='c')i++; }break;
      case 'c':snprintf(b,64,"cr%u",(w>>23)&7);put(b);break; case 'k':snprintf(b,64,"cr%u",(w>>18)&7);put(b);break;
      case 'h':N((w>>11)&31);break; case 'n':{u32 v=(w>>11)&31;N(v?v:32);}break; case 'M':case 'H':N((w>>6)&31);break; case 'E':N((w>>1)&31);break;
      case 't':case 'y':N((w>>21)&31);break; case 'x':N((w>>16)&31);break; case 'z':N((w>>11)&31);break;
      case 'p':N(((w>>16)&31)|(((w>>11)&31)<<5));break; case 'r':N((w>>16)&15);break;
      case 'K':snprintf(b,64,"0x%X",(w>>12)&255);put(b);break; case 'F':snprintf(b,64,"0x%X",(w>>17)&255);put(b);break; case 'I':N((w>>12)&15);break;
      case 'L':case 'P':{ if(!link.empty()){put(link);break;} s32 d=(s32)((w&0x03FFFFFC)<<6)>>6; snprintf(b,64,"0x%X",c=='L'?pc+d:(u32)d);put(b);}break;
      case 'l':{ if(!link.empty()){put(link);break;} s32 d=(int16_t)(w&0xFFFC); snprintf(b,64,"0x%X",pc+d);put(b);}break;
    } }
  std::string n=o->name; if(r.empty()) return n; while(n.size()<8)n+=' '; return n+(n.back()==' '?"":" ")+r;
}
inline bool num(std::string s,int64_t&v){ size_t i=0;bool neg=false; while(i<s.size()&&isspace((unsigned char)s[i]))i++; if(i<s.size()&&(s[i]=='-'||s[i]=='+')){neg=s[i]=='-';i++;} if(i>=s.size()||!isdigit((unsigned char)s[i]))return false;
  char*e;bool hx=s.size()>i+1&&(s[i+1]|32)=='x'; if(hx&&!isxdigit((unsigned char)s[i+2]))return false; unsigned long long q=strtoull(s.c_str()+i,&e,hx?16:10); while(*e&&isspace((unsigned char)*e))e++; if(*e||q>0xFFFFFFFFull)return false; v=neg?-(int64_t)q:(int64_t)q; return true; }
inline bool assemble(const std::string&line,u32 pc,u32&out,std::string&err){
  std::string mn,rest; size_t i=0; while(i<line.size()&&isspace((unsigned char)line[i]))i++;
  while(i<line.size()&&!isspace((unsigned char)line[i]))mn+=(char)tolower((unsigned char)line[i++]); rest=line.substr(i);
  size_t cm=rest.find_first_of(";#"); if(cm!=std::string::npos)rest=rest.substr(0,cm);
  std::vector<std::string> tk; {std::string c;bool any=false; for(char ch:rest){ if(ch==','){tk.push_back(c);c="";any=true;} else if(!isspace((unsigned char)ch))c+=(char)tolower((unsigned char)ch);} if(any||!c.empty())tk.push_back(c);}
  if(mn==".long"||mn==".word"){int64_t v; if(tk.size()!=1||!num(tk[0],v)){err="Expected one number after "+mn+".";return false;} out=(u32)v;return true;}
  if(mn=="subi"&&tk.size()==3){mn="addi";int64_t v;if(num(tk[2],v))tk[2]=std::to_string(-v);}
  if(mn=="sub"&&tk.size()==3){mn="subf";std::swap(tk[1],tk[2]);}
  if(mn.empty()){err="Type an instruction, for example: li r3, 1";return false;}
  bool known=false; std::string e2;
  for(auto&o:table()){ if(o.name!=mn)continue; known=true; u32 w=o.val; size_t t=0; bool ok=true; std::string e;
    auto fail=[&](const std::string&m){ok=false;if(e.empty())e=m;};
    auto next=[&]()->std::string{ if(t>=tk.size()){fail("Not enough operands for "+mn+".");return "";} return tk[t++]; };
    auto reg=[&](char p,int sh){ std::string s=next(); if(!ok)return; if(p=='r'&&s=="sp")s="r1"; int64_t v; if(s.size()<2||s[0]!=p||!num(s.substr(1),v)||v<0||v>31){fail("\""+s+"\" should be a register, "+p+"0 to "+p+"31.");return;} w|=(u32)v<<sh; };
    auto im=[&](int64_t lo,int64_t hi,int64_t&v){ std::string s=next(); if(!ok)return; if(!num(s,v)){fail("\""+s+"\" is not a number.");return;} if(v<lo||v>hi)fail("\""+s+"\" is out of range ("+std::to_string(lo)+" to "+std::to_string(hi)+")."); };
    auto mem=[&](int bits){ std::string s=next(); if(!ok)return; size_t p=s.find('('); int64_t v=0,r; if(p==std::string::npos||s.back()!=')'){fail("\""+s+"\" should look like 0x10(r3).");return;}
      std::string rs=s.substr(p+1,s.size()-p-2),ds=s.substr(0,p); if(rs=="sp")rs="r1"; if(!ds.empty()&&!num(ds,v)){fail("\""+ds+"\" is not a number.");return;}
      if(rs.size()<2||rs[0]!='r'||!num(rs.substr(1),r)||r<0||r>31){fail("\""+rs+"\" should be a register.");return;}
      int64_t lim=1ll<<(bits-1); if(v<-lim||v>=lim){fail("Offset \""+ds+"\" is out of range.");return;} w|=((u32)v&((1u<<bits)-1))|((u32)r<<16); };
    auto cr=[&](int sh,bool opt){ if(opt){ if(t>=tk.size()||tk[t].compare(0,2,"cr"))return; } std::string s=next(); if(!ok)return; int64_t v; if(s.compare(0,2,"cr")||!num(s.substr(2),v)||v<0||v>7){fail("\""+s+"\" should be cr0 to cr7.");return;} w|=(u32)v<<sh; };
    int64_t v=0;
    for(size_t k=0;k<o.ops.size()&&ok;k++) switch(o.ops[k]){
      case 'd':reg('r',21);break; case 'a':reg('r',16);break; case 'b':reg('r',11);break;
      case 'D':reg('f',21);break; case 'A':reg('f',16);break; case 'B':reg('f',11);break; case 'C':reg('f',6);break;
      case 'i':im(-32768,32767,v);w|=v&0xFFFF;break; case 'u':im(0,65535,v);w|=v&0xFFFF;break; case 'v':im(-32768,65535,v);w|=v&0xFFFF;break;
      case 'm':mem(16);break; case 'q':mem(12);break;
      case 'W':im(0,1,v);w|=(u32)v<<15;break; case 'g':im(0,7,v);w|=(u32)v<<12;break; case 'w':im(0,1,v);w|=(u32)v<<10;break; case 'G':im(0,7,v);w|=(u32)v<<7;break;
      case '?':{bool c=k+1<o.ops.size()&&o.ops[k+1]=='c'; cr(c?23:18,true); if(c)k++;}break;
      case 'c':cr(23,false);break; case 'k':cr(18,false);break;
      case 'h':im(0,31,v);w|=(u32)v<<11; if(o.special==SP_SLWI){if(!v)fail("Shift must be 1 to 31.");w|=(31-(u32)v)<<1;}break;
      case 'H':im(1,31,v);w|=((u32)v<<6)|((32-(u32)v)<<11);break;
      case 'n':im(1,32,v);w|=((u32)v&31)<<11;break; case 'M':im(0,31,v);w|=(u32)v<<6;break; case 'E':im(0,31,v);w|=(u32)v<<1;break;
      case 't':case 'y':im(0,31,v);w|=(u32)v<<21; if(o.special==SP_CR3)w|=((u32)v<<16)|((u32)v<<11); break;
      case 'x':im(0,31,v);w|=(u32)v<<16;break; case 'z':im(0,31,v);w|=(u32)v<<11;break;
      case 'p':im(0,1023,v);w|=(((u32)v&31)<<16)|(((u32)v>>5)<<11);break; case 'r':im(0,15,v);w|=(u32)v<<16;break;
      case 'K':im(0,255,v);w|=(u32)v<<12;break; case 'F':im(0,255,v);w|=(u32)v<<17;break; case 'I':im(0,15,v);w|=(u32)v<<12;break;
      case 'P':im(-0x2000000,0x1FFFFFC,v);if(ok&&(v&3))fail("Target must be a multiple of 4.");w|=(u32)v&0x03FFFFFC;break;
      case 'L':case 'l':{ im(0,0xFFFFFFFFll,v); if(!ok)break; int64_t d=v-(int64_t)pc; bool L=o.ops[k]=='L'; int64_t lim=L?0x2000000:0x8000; if(d&3)fail("Branch target must be a multiple of 4."); else if(d<-lim||d>=lim)fail("Branch target is too far away."); w|=(u32)d&(L?0x03FFFFFC:0xFFFC);}break;
    }
    if(ok&&o.special==SP_SB)w|=((w>>21)&31)<<11;
    if(ok&&t<tk.size())fail("Too many operands for "+mn+".");
    if(ok){out=w;return true;} if(e2.empty())e2=e; }
  err=known?e2:"Unknown instruction \""+mn+"\"."; return false;
}
} // namespace
