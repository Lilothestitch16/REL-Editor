// A small Wii processor (Broadway, user-level instructions) plus a loader for .rel modules.
// Memory outside the two RAM areas reads as zero and ignores writes, so unfinished game objects can't crash it.
#pragma once
#include "rel.hpp"
#include <functional>
#include <unordered_map>
#include <cmath>
namespace wii { typedef uint64_t u64;
struct Stop{std::string why;};
struct Cpu{
  static const u32 M1=0x01800000,M2=0x04000000; Bytes ram; u32 r[32]={},cr=0,lr=0,ctr=0,xer=0,pc=0; double f0[32]={},f1[32]={}; u32 gqr[8]={}; u64 steps=0,limit=0; u32 wild=0; u32 dummy[4]={};
  typedef std::function<void(Cpu&)> Fn; std::vector<Fn> hooks; std::vector<u32> hookOrig; Fn native; u32 codeLo=0,codeHi=0;
  Cpu():ram((size_t)M1+M2){gqr[2]=0x00040004;gqr[3]=0x00050005;gqr[4]=0x00060006;gqr[5]=0x00070007;} // the number formats every Wii program sets at startup: u8, u16, s8, s16
  u8*p(u32 a,u32 n=4){ u32 k=a&0x3FFFFFFF;if((a>>28)==8&&k<=M1-n)return &ram[k];if((a>>28)==9&&a-0x90000000u<=M2-n)return &ram[M1+(a-0x90000000u)];wild++;memset(dummy,0,16);return (u8*)dummy; }
  bool ok(u32 a){return ((a>>28)==8&&(a&0x0FFFFFFF)<M1)||((a>>28)==9&&a-0x90000000u<M2);}
  u32 rd(u32 a){return rd32(p(a));} void wr(u32 a,u32 v){wr32(p(a),v);} u32 rh(u32 a){u8*q=p(a,2);return q[0]<<8|q[1];} void wh(u32 a,u32 v){u8*q=p(a,2);q[0]=v>>8;q[1]=v;} u32 rb(u32 a){return *p(a,1);} void wb(u32 a,u32 v){*p(a,1)=v;}
  float rf(u32 a){u32 v=rd(a);float f;memcpy(&f,&v,4);return f;} void wf(u32 a,float f){u32 v;memcpy(&v,&f,4);wr(a,v);}
  double rdd(u32 a){u64 v=(u64)rd(a)<<32|rd(a+4);double d;memcpy(&d,&v,8);return d;} void wrd(u32 a,double d){u64 v;memcpy(&v,&d,8);wr(a,v>>32);wr(a+4,(u32)v);}
  std::string str(u32 a){std::string s;for(int i=0;i<200;i++){u8 c=rb(a+i);if(!c)break;s+=(char)c;}return s;}
  u32 heap=0x90000000; u32 alloc(u32 n,u32 al=32){heap=(heap+al-1)&~(al-1);u32 a=heap;heap+=n+32;if(heap>0x94000000)throw Stop{"The module asked for more memory than the viewer has."};memset(p(a,n?n:1),0,n);return a;}
  // replace the first instruction of a function with a call to native code; keep=true runs the function afterwards
  void hook(u32 a,Fn f){hookOrig.push_back(rd(a));hooks.push_back(f);wr(a,(u32)hooks.size());}
  void cmp(int c,int64_t a,int64_t b){u32 v=a<b?8:a>b?4:2;v|=xer>>31;setcr(c,v);} void setcr(int c,u32 v){int s=28-4*c;cr=(cr&~(15u<<s))|v<<s;} void rc(u32 v){cmp(0,(int32_t)v,0);}
  static u32 rot(u32 v,int n){return n?v<<n|v>>(32-n):v;} static u32 mask(int b,int e){u32 m=0xFFFFFFFFu>>b,n=0xFFFFFFFFu<<(31-e);return b<=e?m&n:m|n;}
  bool cond(u32 w){int bo=w>>21&31,bi=w>>16&31;bool c=true;if(!(bo&4)){ctr--;c=(ctr!=0)!=((bo&2)!=0);}bool k=(bo&16)||((cr>>(31-bi)&1)==(u32)(bo>>3&1));return c&&k;}
  void sf(int d,double v){f0[d]=f1[d]=(float)v;} static double inv(double v){return 1/v;}
  double dq(u32 a,int t,int s,u32&n){ double k=ldexp(1.0,-(s&32?s-64:s)); switch(t){case 4:n=1;return rb(a)*k;case 5:n=2;return rh(a)*k;case 6:n=1;return (int8_t)rb(a)*k;case 7:n=2;return (int16_t)rh(a)*k;}n=4;return rf(a); }
  void eq(u32 a,int t,int s,double v,u32&n){ double k=v*ldexp(1.0,s&32?s-64:s);auto cl=[&](double lo,double hi){return (int)(k<lo?lo:k>hi?hi:k);};switch(t){case 4:n=1;wb(a,cl(0,255));return;case 5:n=2;wh(a,cl(0,65535));return;case 6:n=1;wb(a,cl(-128,127));return;case 7:n=2;wh(a,cl(-32768,32767));return;}n=4;wf(a,(float)v); }
  static int toI(double v){return std::isnan(v)?(int)0x80000000:v>=2147483647.0?0x7FFFFFFF:v<=-2147483648.0?(int)0x80000000:(int)v;}
  // run one guest function to its return
  u32 call(u32 a,std::initializer_list<u32> args={},std::initializer_list<double> fa={}){ int i=3;for(u32 v:args)r[i++]=v;i=1;for(double v:fa){f0[i]=f1[i]=v;i++;} u32 sl=lr,sp=pc,s1=r[1];if(!r[1])r[1]=0x817FFF00;s1=r[1];r[1]=(r[1]-64)&~15u;wr(r[1],0);lr=0xFFFF0000;pc=a;run(0xFFFF0000);lr=sl;pc=sp;r[1]=s1;return r[3]; }
  void run(u32 end){ for(;;){ if(pc==end)return; if(pc<codeLo||pc>=codeHi){ if(++steps>limit||(!pc&&!lr))throw Stop{"The module's code jumped to an empty address. It may be waiting for a part of the game the viewer doesn't have."}; native(*this); continue; } if(++steps>limit)throw Stop{"The module's code didn't finish. It may be waiting for a part of the game the viewer doesn't have."}; u32 w=rd32(&ram[pc&0x0FFFFFFF]); step(w); } }
  void step(u32 w){ u32 n=pc+4;int D=w>>21&31,A=w>>16&31,B=w>>11&31,C=w>>6&31;int im=(int16_t)w;u32 ui=w&0xFFFF;u32 ea=(A?r[A]:0)+im;
    switch(w>>26){
    case 0:{ if(!w||w>hooks.size())throw Stop{fmt("The module ran into data at %08X.",pc)};u32 o=hookOrig[w-1],at=pc;hooks[w-1](*this);if(pc!=at)return;step(o);return;}
    case 4:ps(w);break;
    case 7:r[D]=(u32)((int64_t)(int32_t)r[A]*im);break; case 8:{u64 v=(u64)(u32)~r[A]+(u32)im+1;r[D]=(u32)v;ca(v>>32);}break;
    case 10:cmp(D>>2,(int64_t)r[A],(int64_t)ui);break; case 11:cmp(D>>2,(int32_t)r[A],im);break;
    case 12:case 13:{u64 v=(u64)r[A]+(u32)im;r[D]=(u32)v;ca(v>>32);if(w>>26==13)rc(r[D]);}break; case 14:r[D]=ea;break; case 15:r[D]=(A?r[A]:0)+(ui<<16);break;
    case 16:{bool t=cond(w);u32 to=(w&2?0:pc)+(int16_t)(w&0xFFFC);if(w&1)lr=n;if(t)n=to;}break; case 17:break; case 18:{int li=(int)(w<<6)>>6&~3;if(w&1)lr=n;n=(w&2?0:pc)+li;}break;
    case 19:{int x=w>>1&1023;if(x==16){bool t=cond(w);u32 to=lr&~3u;if(w&1)lr=n;if(t)n=to;}else if(x==528){bool t=cond(w|4u<<21);if(w&1)lr=n;if(t)n=ctr&~3u;}else if(x==0){setcr(D>>2,cr>>(28-4*(A>>2))&15);}else if(x!=150){u32 a=cr>>(31-A)&1,b=cr>>(31-B)&1,v=0;switch(x){case 257:v=a&b;break;case 449:v=a|b;break;case 193:v=a^b;break;case 225:v=!(a&b);break;case 33:v=!(a|b);break;case 289:v=a==b;break;case 129:v=a&!b;break;case 417:v=a|!b;break;}cr=(cr&~(1u<<(31-D)))|v<<(31-D);}}break;
    case 20:{u32 m=mask(C,w>>1&31);r[A]=(r[A]&~m)|(rot(r[D],B)&m);if(w&1)rc(r[A]);}break; case 21:r[A]=rot(r[D],B)&mask(C,w>>1&31);if(w&1)rc(r[A]);break; case 23:r[A]=rot(r[D],r[B]&31)&mask(C,w>>1&31);if(w&1)rc(r[A]);break;
    case 24:r[A]=r[D]|ui;break;case 25:r[A]=r[D]|ui<<16;break;case 26:r[A]=r[D]^ui;break;case 27:r[A]=r[D]^ui<<16;break;case 28:r[A]=r[D]&ui;rc(r[A]);break;case 29:r[A]=r[D]&ui<<16;rc(r[A]);break;
    case 31:x31(w,D,A,B);break;
    case 33:r[A]=ea;/*fall*/case 32:r[D]=rd(ea);break;case 35:r[A]=ea;/*fall*/case 34:r[D]=rb(ea);break;case 37:r[A]=ea;/*fall*/case 36:wr(ea,A==D&&(w>>26)==37?ea-(u32)(int16_t)(w&0xFFFF):r[D]);break;case 39:r[A]=ea;/*fall*/case 38:wb(ea,r[D]);break;case 41:r[A]=ea;/*fall*/case 40:r[D]=rh(ea);break;case 43:r[A]=ea;/*fall*/case 42:r[D]=(int16_t)rh(ea);break;case 45:r[A]=ea;/*fall*/case 44:wh(ea,r[D]);break;
    case 46:for(int i=D;i<32;i++,ea+=4)r[i]=rd(ea);break;case 47:for(int i=D;i<32;i++,ea+=4)wr(ea,r[i]);break;
    case 49:r[A]=ea;/*fall*/case 48:f0[D]=f1[D]=rf(ea);break;case 51:r[A]=ea;/*fall*/case 50:f0[D]=rdd(ea);break;case 53:r[A]=ea;/*fall*/case 52:wf(ea,(float)f0[D]);break;case 55:r[A]=ea;/*fall*/case 54:wrd(ea,f0[D]);break;
    case 56:case 57:{int d=(int)(w<<20)>>20;u32 e=(A?r[A]:0)+d,g=gqr[w>>12&7]>>16,q;if(w>>26==57)r[A]=e;f0[D]=dq(e,g&7,g>>8&63,q);f1[D]=w>>15&1?1.0:dq(e+q,g&7,g>>8&63,q);}break;
    case 60:case 61:{int d=(int)(w<<20)>>20;u32 e=(A?r[A]:0)+d,g=gqr[w>>12&7],q;if(w>>26==61)r[A]=e;eq(e,g&7,g>>8&63,f0[D],q);if(!(w>>15&1))eq(e+q,g&7,g>>8&63,f1[D],q);}break;
    case 59:{double a=f0[A],b=f0[B],c=f0[C],v=0;switch(w>>1&31){case 18:v=a/b;break;case 20:v=a-b;break;case 21:v=a+b;break;case 24:v=1/b;break;case 25:v=a*c;break;case 28:v=a*c-b;break;case 29:v=a*c+b;break;case 30:v=-(a*c-b);break;case 31:v=-(a*c+b);break;default:bad(w);}sf(D,v);}break;
    case 63:x63(w,D,A,B,C);break;
    default:bad(w);} pc=n; }
  void bad(u32 w){throw Stop{fmt("Instruction %08X at %08X isn't supported.",w,pc)};}
  void ca(u32 c){xer=(xer&~0x20000000u)|(c?0x20000000u:0);} u32 cy()const{return xer>>29&1;}
  void x31(u32 w,int D,int A,int B){ int x=w>>1&1023;u32 a=r[A],b=r[B],s=r[D];u32 ea=(A?a:0)+b;bool R=w&1; auto L=[&](u32 v){r[A]=v;if(R)rc(v);}; auto X=[&](u32 v){r[D]=v;if(R)rc(v);}; auto add=[&](u32 p1,u32 q,u32 c){u64 v=(u64)p1+q+c;ca(v>>32);X((u32)v);};
    switch(x){case 0:cmp(D>>2,(int32_t)a,(int32_t)b);break;case 32:cmp(D>>2,(int64_t)a,(int64_t)b);break; case 28:L(s&b);break;case 60:L(s&~b);break;case 124:L(~(s|b));break;case 284:L(~(s^b));break;case 316:L(s^b);break;case 412:L(s|~b);break;case 444:L(s|b);break;case 476:L(~(s&b));break;
    case 24:L(b&32?0:s<<(b&31));break;case 536:L(b&32?0:s>>(b&31));break;case 792:{int k=b&63;int32_t v=s;u32 o=k>31?(v<0?~0u:0):(u32)(v>>k);ca(v<0&&(k>31||(s&((1ull<<k)-1))));L(o);}break;case 824:{int k=B;int32_t v=s;ca(v<0&&(s&((1ull<<k)-1)));L((u32)(v>>k));}break;
    case 26:{u32 k=0;for(u32 v=s;k<32&&!(v&0x80000000);v<<=1)k++;L(k);}break;case 922:L((int16_t)s);break;case 954:L((int8_t)s);break;
    case 266:case 778:X(a+b);break;case 40:case 552:X(b-a);break;case 104:case 616:X(0-a);break;case 235:case 747:X(a*b);break;case 75:X((u32)((int64_t)(int32_t)a*(int32_t)b>>32));break;case 11:X((u32)((u64)a*b>>32));break;case 491:case 1003:X(b&&!(a==0x80000000&&b==~0u)?(u32)((int32_t)a/(int32_t)b):0);break;case 459:case 971:X(b?a/b:0);break;
    case 10:case 522:add(a,b,0);break;case 138:add(a,b,cy());break;case 202:add(a,0,cy());break;case 234:add(a,~0u,cy());break;case 8:add(~a,b,1);break;case 136:add(~a,b,cy());break;case 200:add(~a,0,cy());break;case 232:add(~a,~0u,cy());break;
    case 23:r[D]=rd(ea);break;case 55:r[A]=ea;r[D]=rd(ea);break;case 87:r[D]=rb(ea);break;case 119:r[A]=ea;r[D]=rb(ea);break;case 279:r[D]=rh(ea);break;case 311:r[A]=ea;r[D]=rh(ea);break;case 343:r[D]=(int16_t)rh(ea);break;case 375:r[A]=ea;r[D]=(int16_t)rh(ea);break; case 20:r[D]=rd(ea);break;
    case 151:wr(ea,s);break;case 183:r[A]=ea;wr(ea,s);break;case 215:wb(ea,s);break;case 247:r[A]=ea;wb(ea,s);break;case 407:wh(ea,s);break;case 439:r[A]=ea;wh(ea,s);break;case 150:wr(ea,s);setcr(0,2);break;case 534:{u32 v=rd(ea);r[D]=v>>24|(v>>8&0xFF00)|(v<<8&0xFF0000)|v<<24;}break;case 662:wr(ea,s>>24|(s>>8&0xFF00)|(s<<8&0xFF0000)|s<<24);break;
    case 535:f0[D]=f1[D]=rf(ea);break;case 567:r[A]=ea;f0[D]=f1[D]=rf(ea);break;case 599:f0[D]=rdd(ea);break;case 631:r[A]=ea;f0[D]=rdd(ea);break;case 663:wf(ea,(float)f0[D]);break;case 695:r[A]=ea;wf(ea,(float)f0[D]);break;case 727:wrd(ea,f0[D]);break;case 759:r[A]=ea;wrd(ea,f0[D]);break;case 983:{u64 v;memcpy(&v,&f0[D],8);wr(ea,(u32)v);}break;
    case 19:r[D]=cr;break;case 144:{u32 m=0;for(int i=0;i<8;i++)if(w>>(12+i)&1)m|=15u<<(4*i);cr=(cr&~m)|(s&m);}break;
    case 339:{int p2=(w>>16&31)|(w>>11&31)<<5;r[D]=p2==8?lr:p2==9?ctr:p2==1?xer:p2>=912&&p2<920?gqr[p2-912]:0;}break;case 467:{int p2=(w>>16&31)|(w>>11&31)<<5;if(p2==8)lr=s;else if(p2==9)ctr=s;else if(p2==1)xer=s;else if(p2>=912&&p2<920)gqr[p2-912]=s;}break;
    case 371:r[D]=(u32)steps;break;case 83:r[D]=0x8000;break;case 146:case 598:case 854:case 86:case 54:case 278:case 246:case 470:case 982:case 306:case 566:break;case 1014:{u32 e=ea&~31u;if(ok(e))memset(p(e,32),0,32);}break;
    default:bad(w);} }
  void fcmp(int c,double a,double b){setcr(c,std::isnan(a)||std::isnan(b)?1:a<b?8:a>b?4:2);}
  void x63(u32 w,int D,int A,int B,int C){ double a=f0[A],b=f0[B],c=f0[C];int x=w>>1&1023; switch(x){case 0:case 32:fcmp(D>>2,a,b);return;case 12:sf(D,b);return;case 14:case 15:{int v=x==15?toI(b):toI(nearbyint(b));u64 q=0xFFF8000000000000ull|(u32)v;memcpy(&f0[D],&q,8);}return;case 40:f0[D]=-b;f1[D]=-f1[B];return;case 72:f0[D]=b;f1[D]=f1[B];return;case 136:f0[D]=-fabs(b);return;case 264:f0[D]=fabs(b);return;case 583:{u64 q=0xFFF8000000000000ull;memcpy(&f0[D],&q,8);}return;case 711:case 70:case 38:case 134:case 64:return;}
    double v=0;switch(w>>1&31){case 18:v=a/b;break;case 20:v=a-b;break;case 21:v=a+b;break;case 23:v=a>=0?c:b;break;case 25:v=a*c;break;case 26:v=b>0?1/sqrt(b):b==0?INFINITY:NAN;break;case 28:v=a*c-b;break;case 29:v=a*c+b;break;case 30:v=-(a*c-b);break;case 31:v=-(a*c+b);break;default:bad(w);}f0[D]=v; }
  void ps(u32 w){ int D=w>>21&31,A=w>>16&31,B=w>>11&31,C=w>>6&31;int x=w>>1&1023;double a0=f0[A],a1=f1[A],b0=f0[B],b1=f1[B],c0=f0[C],c1=f1[C],u=0,v=0;
    switch(x){case 0:case 32:fcmp(D>>2,a0,b0);return;case 64:case 96:fcmp(D>>2,a1,b1);return;case 40:u=-b0;v=-b1;goto s;case 72:u=b0;v=b1;goto s;case 136:u=-fabs(b0);v=-fabs(b1);goto s;case 264:u=fabs(b0);v=fabs(b1);goto s;case 528:u=a0;v=b0;goto s;case 560:u=a0;v=b1;goto s;case 592:u=a1;v=b0;goto s;case 624:u=a1;v=b1;goto s;}
    if((x&63)==6||(x&63)==38){u32 g=gqr[w>>7&7]>>16,q,e=(A?r[A]:0)+r[B];if((x&63)==38)r[A]=e;f0[D]=dq(e,g&7,g>>8&63,q);f1[D]=w>>10&1?1.0:dq(e+q,g&7,g>>8&63,q);return;} if((x&63)==7||(x&63)==39){u32 g=gqr[w>>7&7],q,e=(A?r[A]:0)+r[B];if((x&63)==39)r[A]=e;eq(e,g&7,g>>8&63,f0[D],q);if(!(w>>10&1))eq(e+q,g&7,g>>8&63,f1[D],q);return;}
    switch(x&31){case 10:u=a0+b1;v=c1;break;case 11:u=c0;v=a0+b1;break;case 12:u=a0*c0;v=a1*c0;break;case 13:u=a0*c1;v=a1*c1;break;case 14:u=a0*c0+b0;v=a1*c0+b1;break;case 15:u=a0*c1+b0;v=a1*c1+b1;break;case 18:u=a0/b0;v=a1/b1;break;case 20:u=a0-b0;v=a1-b1;break;case 21:u=a0+b0;v=a1+b1;break;case 23:f0[D]=a0>=0?c0:b0;f1[D]=a1>=0?c1:b1;return;case 24:u=1/b0;v=1/b1;break;case 25:u=a0*c0;v=a1*c1;break;case 26:u=1/sqrt(b0);v=1/sqrt(b1);break;case 28:u=a0*c0-b0;v=a1*c1-b1;break;case 29:u=a0*c0+b0;v=a1*c1+b1;break;case 30:u=-(a0*c0-b0);v=-(a1*c1-b1);break;case 31:u=-(a0*c0+b0);v=-(a1*c1+b1);break;default:bad(w);} s:f0[D]=(float)u;f1[D]=(float)v; }
};
// one module placed in memory
struct Loaded{u32 id=0;std::vector<u32> sec;std::vector<u32> size;};
struct Loader{ std::map<u32,Loaded> mods; u32 next=0x80600000;
  Loaded&place(Cpu&c,Rel&m){ Loaded l;l.id=m.id();for(auto&s:m.sections()){next=(next+31)&~31u;u32 a=0;if(s.size){a=next;if(s.size>0x01800000||next+s.size>0x817C0000)throw Stop{"The modules don't fit in the viewer's memory."};if(s.off&&!s.bss)memcpy(c.p(a,s.size),&m.img[s.off],s.size);next+=s.size;}l.sec.push_back(a);l.size.push_back(s.size);}return mods[l.id]=l; }
  // after all modules are placed
  void link(Cpu&c,Rel&m){ auto&l=mods[m.id()];for(auto&g:m.imp)for(auto&q:g.r){u32 t;if(!g.module)t=q.addend;else{auto i=mods.find(g.module);if(i==mods.end()||q.tsec>=i->second.sec.size()||!i->second.sec[q.tsec])t=0x80003000;else t=i->second.sec[q.tsec]+q.addend;} if(q.sec>=l.sec.size()||!l.sec[q.sec])continue;u32 a=l.sec[q.sec]+q.off;if(q.type==R_REL24)c.wr(a,(c.rd(a)&0xFC000003)|((t-a)&0x3FFFFFC));else if(q.type==R_LO)c.wh(a,t);else if(q.type==R_HI)c.wh(a,t>>16);else if(q.type==R_HA)c.wh(a,(t+0x8000)>>16);else if(q.type==R_ADDR32)c.wr(a,t);} }
};
}
