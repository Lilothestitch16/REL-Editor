// Reader for Super Smash Bros. Brawl .pac / .pcs archives and the models and textures inside them.
// No Windows code in here. Every read is bounds checked, so a damaged file gives an error instead of a crash.
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <functional>
#include <array>
namespace brawl {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef std::vector<u8> Buf; typedef std::string Str;
struct Bad:std::runtime_error{using std::runtime_error::runtime_error;};
struct Rd{ // big-endian view
  const u8*p=nullptr;size_t n=0;
  Rd(){} Rd(const Buf&b):p(b.data()),n(b.size()){}
  const u8*at(size_t o,size_t k)const{if(o>n||k>n-o)throw Bad("The data ends too early or an offset points outside it.");return p+o;}
  u8 b(size_t o)const{return *at(o,1);} u16 h(size_t o)const{auto q=at(o,2);return (u16)(q[0]<<8|q[1]);} u32 w(size_t o)const{auto q=at(o,4);return (u32)q[0]<<24|q[1]<<16|q[2]<<8|q[3];}
  int i(size_t o)const{return (int)w(o);} float f(size_t o)const{u32 v=w(o);float r;memcpy(&r,&v,4);return std::isfinite(r)?r:0.f;}
  bool tag(size_t o,const char*t)const{return o+4<=n&&!memcmp(p+o,t,4);}
  Str s(size_t o)const{if(o<4)return "";u32 k=w(o-4);if(k>1024)return "";auto q=at(o,k);return Str((const char*)q,k);}
};
// ------------------------------------------------ LZ77 (0x10, and the extended 0x11 form)
inline bool isLz(const u8*p,size_t n){return n>8&&(p[0]==0x10||p[0]==0x11);}
inline Buf unlz(const u8*d,size_t n){
  if(!isLz(d,n))throw Bad("This isn't compressed data.");
  Rd r;r.p=d;r.n=n;bool ext=d[0]&15;size_t sz=d[1]|d[2]<<8|(size_t)d[3]<<16,p=4;if(!sz){sz=(size_t)d[4]|d[5]<<8|d[6]<<16|(size_t)d[7]<<24;p=8;}
  if(sz>512u<<20||sz>n*(ext?24000ull:10ull)+64)throw Bad("The compressed data has an impossible size.");
  Buf o;o.reserve(sz);
  while(o.size()<sz){u8 f=r.b(p++);for(int i=0;i<8&&o.size()<sz;i++,f<<=1){ if(!(f&0x80)){o.push_back(r.b(p++));continue;}
    size_t l,k;u8 a=r.b(p),b=r.b(p+1);if(!ext){l=(a>>4)+3;k=((a&15)<<8|b)+1;p+=2;}else if(a>>4==0){l=((a&15)<<4|b>>4)+0x11;k=((b&15)<<8|r.b(p+2))+1;p+=3;}else if(a>>4==1){u8 c=r.b(p+2);l=((a&15)<<12|b<<4|c>>4)+0x111;k=((c&15)<<8|r.b(p+3))+1;p+=4;}else{l=(a>>4)+1;k=((a&15)<<8|b)+1;p+=2;}
    if(k>o.size())throw Bad("The compressed data is damaged.");for(;l--&&o.size()<sz;)o.push_back(o[o.size()-k]);}}
  return o;}
// ------------------------------------------------ BRRES groups
typedef std::vector<std::pair<Str,size_t>> Dict;
inline Dict dict(const Rd&r,size_t o){Dict d;u32 n=r.w(o+4);if(n>20000)throw Bad("A list in the file is damaged.");for(u32 i=1;i<=n;i++){size_t e=o+8+16*(size_t)i;int a=r.i(e+8),b=r.i(e+12);d.push_back({a?r.s(o+a):Str(),b?o+b:0});}return d;}
struct Mtx{float m[12]={1,0,0,0,0,1,0,0,0,0,1,0};
  void pt(const float*a,float*o)const{for(int i=0;i<3;i++)o[i]=m[i*4]*a[0]+m[i*4+1]*a[1]+m[i*4+2]*a[2]+m[i*4+3];}
  void dir(const float*a,float*o)const{float s=0;for(int i=0;i<3;i++){o[i]=m[i*4]*a[0]+m[i*4+1]*a[1]+m[i*4+2]*a[2];s+=o[i]*o[i];}s=s>0?1/sqrtf(s):0;for(int i=0;i<3;i++)o[i]*=s;}};
struct Vert{float p[3],n[3];u8 c[2][4];float uv[8][2];};
struct Obj{Str name;int mat=-1,bone=-1,prio=0,index=0,seq=0;bool xlu=false,drawn=false,hidden=false,normals=false;std::vector<Vert> v;std::vector<int> node;Str problem;};
struct Bone{Str name;int parent=-1;bool visible=true;float s[3],r[3],t[3];Mtx world,inv;u32 flags=0;};
struct TexRef{Str tex,pal;int map=0,wrapS=1,wrapT=1,minF=1,magF=1;};
struct TexGen{u32 xf=0;int mode=0;float sx=1,sy=1,rot=0,tx=0,ty=0;};
struct Stage{u32 col=0,alp=0;int map=0,coord=0,ras=7;bool tex=false;int kc=0,ka=0;};
struct Mat{Str name;bool xlu=false;int lightSet=-1,fog=-1;int cull=2;std::vector<TexRef> refs;std::vector<TexGen> gens;int texMode=0;
  float chanMat[2][4],chanAmb[2][4];u32 chanC[2]={0,0},chanA[2]={0,0};int nChan=0;
  u32 alphaFn=0x3F0000,zmode=0x17,blend=0x4A0;float reg[4][4]={},kon[4][4]={};u8 swap[4][4]={{0,1,2,3},{0,1,2,3},{0,1,2,3},{0,1,2,3}};std::vector<Stage> st;Str problem;};
struct Model{Str name,problem;int version=0;std::vector<Obj> obj;std::vector<Bone> bone;std::vector<Mat> mat;size_t tris=0;std::vector<int> node;std::map<int,std::vector<std::pair<int,float>>> mix;};
struct Tex{Str name;int w=0,h=0,fmt=0,levels=1;u32 dataLen=0;Str palette;Buf px;Str problem;bool alpha=false;};
inline const char*texFmt(int f){switch(f){case 0:return "I4";case 1:return "I8";case 2:return "IA4";case 3:return "IA8";case 4:return "RGB565";case 5:return "RGB5A3";case 6:return "RGBA8";case 8:return "CI4";case 9:return "CI8";case 10:return "CI14x2";case 14:return "CMPR";}return "unknown";}
struct File; struct Node{Str name,kind;int type=0,index=0,group=0;size_t size=0,packed=0;int redirect=-1;Node*up=nullptr;std::vector<std::unique_ptr<Node>> kids;std::shared_ptr<Buf> data;
  std::shared_ptr<Model> model;std::shared_ptr<Tex> tex;int version=0;};
// ------------------------------------------------ textures
inline void c565(u16 v,u8*o){o[0]=(v>>11)*255/31;o[1]=((v>>5)&63)*255/63;o[2]=(v&31)*255/31;o[3]=255;}
inline void c5a3(u16 v,u8*o){if(v&0x8000){o[0]=((v>>10)&31)*255/31;o[1]=((v>>5)&31)*255/31;o[2]=(v&31)*255/31;o[3]=255;}else{o[0]=((v>>8)&15)*17;o[1]=((v>>4)&15)*17;o[2]=(v&15)*17;o[3]=((v>>12)&7)*255/7;}}
inline void cia8(u16 v,u8*o){o[0]=o[1]=o[2]=v&255;o[3]=v>>8;}
inline void decodeTex(const Rd&r,size_t o,Tex&t,const Rd*pr,size_t po){
  size_t d=o+r.w(o+0x10);t.w=r.h(o+0x1C);t.h=r.h(o+0x1E);t.fmt=r.i(o+0x20);t.levels=r.i(o+0x24);if(!t.w||!t.h||t.w>4096||t.h>4096)throw Bad("The texture has an impossible size.");
  static const int BW[]={8,8,8,4,4,4,4,0,8,8,4,0,0,0,8},BH[]={8,4,4,4,4,4,4,0,8,4,4,0,0,0,8},BS[]={32,32,32,32,32,32,64,0,32,32,32,0,0,0,32};if(t.fmt<0||t.fmt>14||!BW[t.fmt])throw Bad("This texture format isn't supported.");
  std::vector<u8> pal;u32 pn=0;if(t.fmt>=8&&t.fmt<=10){if(!pr)throw Bad("The palette for this texture isn't in the file.");size_t q=po+pr->w(po+0x10);int pf=pr->i(po+0x18);pn=pr->h(po+0x1C);for(u32 i=0;i<pn;i++){u8 c[4];u16 v=pr->h(q+2*i);if(pf==0)cia8(v,c);else if(pf==1)c565(v,c);else c5a3(v,c);pal.insert(pal.end(),c,c+4);}}
  int bw=BW[t.fmt],bh=BH[t.fmt],bs=BS[t.fmt];size_t need=(size_t)((t.w+bw-1)/bw)*((t.h+bh-1)/bh)*bs;const u8*s=r.at(d,need);t.dataLen=(u32)need;t.px.assign((size_t)t.w*t.h*4,0);
  auto put=[&](int x,int y,const u8*c){if(x<t.w&&y<t.h)memcpy(&t.px[((size_t)y*t.w+x)*4],c,4);}; auto pi=[&](u32 i,u8*c){if(i<pn)memcpy(c,&pal[i*4],4);else c[0]=c[1]=c[2]=c[3]=0;};
  for(int by=0;by<t.h;by+=bh)for(int bx=0;bx<t.w;bx+=bw,s+=bs){ u8 c[4];
    if(t.fmt==14){for(int k=0;k<4;k++){const u8*q=s+k*8;u16 a=q[0]<<8|q[1],b=q[2]<<8|q[3];u8 p[4][4];c565(a,p[0]);c565(b,p[1]);for(int j=0;j<3;j++){if(a>b){p[2][j]=(2*p[0][j]+p[1][j])/3;p[3][j]=(p[0][j]+2*p[1][j])/3;}else{p[2][j]=p[3][j]=(p[0][j]+p[1][j])/2;}}p[2][3]=255;p[3][3]=a>b?255:0;for(int y=0;y<4;y++)for(int x=0;x<4;x++)put(bx+(k&1)*4+x,by+(k>>1)*4+y,p[(q[4+y]>>(6-2*x))&3]);}continue;}
    for(int y=0;y<bh;y++)for(int x=0;x<bw;x++){int i=y*bw+x;switch(t.fmt){
      case 0:{u8 v=((s[i>>1]>>(i&1?0:4))&15)*17;c[0]=c[1]=c[2]=c[3]=v;}break; case 1:c[0]=c[1]=c[2]=c[3]=s[i];break; case 2:c[0]=c[1]=c[2]=(s[i]&15)*17;c[3]=(s[i]>>4)*17;break; case 3:cia8(s[2*i]<<8|s[2*i+1],c);break; case 4:c565(s[2*i]<<8|s[2*i+1],c);break; case 5:c5a3(s[2*i]<<8|s[2*i+1],c);break;
      case 6:c[3]=s[2*i];c[0]=s[2*i+1];c[1]=s[32+2*i];c[2]=s[33+2*i];break; case 8:pi((s[i>>1]>>(i&1?0:4))&15,c);break; case 9:pi(s[i],c);break; case 10:pi((s[2*i]<<8|s[2*i+1])&0x3FFF,c);break;}
      put(bx+x,by+y,c);}}
  for(size_t i=3;i<t.px.size();i+=4)if(t.px[i]<250){t.alpha=true;break;} }
// ------------------------------------------------ models
struct Arr{std::vector<float> v;int k=3;std::vector<u8> c;size_t n=0;};
inline float num(const Rd&r,size_t&p,int f,float sc){switch(f){case 0:return r.b(p++)*sc;case 1:return (int8_t)r.b(p++)*sc;case 2:p+=2;return r.h(p-2)*sc;case 3:p+=2;return (int16_t)r.h(p-2)*sc;case 4:p+=4;return r.f(p-4);}throw Bad("A vertex list uses an unknown number format.");}
inline Arr floats(const Rd&r,size_t o,int k,bool flagK){ Arr a;u32 d=r.w(o+8);int f=r.i(o+0x18);float sc=1.f/(1u<<(r.b(o+0x1C)&31));u32 st=r.b(o+0x1D),n=r.h(o+0x1E);if(flagK&&!r.w(o+0x14))k--;a.k=k;a.n=n;a.v.reserve(n*k);for(u32 i=0;i<n;i++){size_t p=o+d+(size_t)i*st;for(int j=0;j<k;j++)a.v.push_back(num(r,p,f,sc));}return a; }
inline void color1(const Rd&r,size_t p,int f,u8*o){ switch(f){case 0:c565(r.h(p),o);return;case 1:case 2:for(int j=0;j<3;j++)o[j]=r.b(p+j);o[3]=255;return;case 3:{u16 v=r.h(p);for(int j=0;j<4;j++)o[j]=((v>>(12-4*j))&15)*17;return;}case 4:{u32 v=r.b(p)<<16|r.h(p+1);for(int j=0;j<4;j++)o[j]=((v>>(18-6*j))&63)*255/63;return;}case 5:for(int j=0;j<4;j++)o[j]=r.b(p+j);return;}throw Bad("A colour list uses an unknown format."); }
// walk a GX display list of register writes
template<class F>inline void regs(const Rd&r,size_t a,size_t e,F f){ u32 mask=0xFFFFFF; while(a<e){u8 c=r.b(a);if(c==0){a++;continue;}if(c==0x61){u32 v=r.w(a+1);u32 reg=v>>24;v&=0xFFFFFF;if(reg==0xFE)mask=v;else{f(0,reg,v,mask);mask=0xFFFFFF;}a+=5;continue;}if(c==0x10){u32 n=r.h(a+1)+1,ad=r.h(a+3);for(u32 i=0;i<n;i++)f(1,ad+i,r.w(a+5+4*i),0xFFFFFFFF);a+=5+4*(size_t)n;continue;}if(c==0x08){a+=6;continue;}return;} }
inline Mat readMat(const Rd&r,size_t o,int ver){ Mat m; m.xlu=r.w(o+0x10)>>31; int ng=r.b(o+0x14),nst=std::min<int>(16,r.b(o+0x16));m.nChan=r.b(o+0x15);m.cull=r.i(o+0x18);m.lightSet=(int8_t)r.b(o+0x1D);m.fog=(int8_t)r.b(o+0x1E); int sh=r.i(o+0x28),nt=r.i(o+0x2C);size_t ro=o+r.w(o+0x30);size_t dl=o+r.w(o+(ver>=10?0x3C:0x38));
  for(int i=0;i<nt&&i<8;i++){size_t q=ro+0x34*i;TexRef t;if(int a=r.i(q))t.tex=r.s(q+a);if(int a=r.i(q+4))t.pal=r.s(q+a);t.map=r.i(q+0x10);t.wrapS=r.i(q+0x18);t.wrapT=r.i(q+0x1C);t.minF=r.i(q+0x20);t.magF=r.i(q+0x24);m.refs.push_back(t);}
  size_t ts=o+(ver>=10?0x1A4:0x1A4);m.texMode=r.i(ts+4);m.gens.resize(std::min(ng,8));for(size_t i=0;i<m.gens.size();i++){auto&g=m.gens[i];size_t q=ts+8+20*i;g.sx=r.f(q);g.sy=r.f(q+4);g.rot=r.f(q+8);g.tx=r.f(q+12);g.ty=r.f(q+16);g.mode=r.b(ts+0xA8+0x34*i+2);g.xf=(5+(u32)i)<<7;}
  for(int i=0;i<2;i++){size_t q=ts+0x248+20*i;for(int j=0;j<4;j++){m.chanMat[i][j]=r.b(q+4+j)/255.f;m.chanAmb[i][j]=r.b(q+8+j)/255.f;}m.chanC[i]=r.w(q+12);m.chanA[i]=r.w(q+16);}
  auto color=[&](u32 reg,u32 v){int k=(reg-0xE0)/2;auto*t=(v>>23&1)?m.kon[k]:m.reg[k];auto s=[&](u32 x){int y=x&0x7FF;if(y&0x400)y-=0x800;return y/255.f;};if(reg&1){t[2]=s(v);t[1]=s(v>>12);}else{t[0]=s(v);t[3]=s(v>>12);}};
  regs(r,dl,std::min(r.n,dl+0x180),[&](int k,u32 reg,u32 v,u32 mask){ if(k==0){if(reg==0xF3)m.alphaFn=v;else if(reg==0x40)m.zmode=v;else if(reg==0x41)m.blend=(m.blend&~mask)|(v&mask);else if(reg>=0xE0&&reg<0xE8)color(reg,v);}else if(reg>=0x1040&&reg<0x1048&&reg-0x1040<m.gens.size())m.gens[reg-0x1040].xf=v; });
  if(!sh){m.problem="no shader";return m;} size_t so=o+sh;m.st.resize(std::max(1,nst)); u32 ksel[8]={},tref[8]={};
  regs(r,so+0x20,std::min(r.n,so+0x200),[&](int k,u32 reg,u32 v,u32 mask){if(k)return;if(reg>=0xC0&&reg<0xE0){u32 i=(reg-0xC0)/2;if(i<m.st.size())(reg&1?m.st[i].alp:m.st[i].col)=v;}else if(reg>=0xF6&&reg<0xFE)ksel[reg-0xF6]=(ksel[reg-0xF6]&~mask)|(v&mask);else if(reg>=0x28&&reg<0x30)tref[reg-0x28]=v;});
  for(int i=0;i<4;i++){m.swap[i][0]=ksel[2*i]&3;m.swap[i][1]=ksel[2*i]>>2&3;m.swap[i][2]=ksel[2*i+1]&3;m.swap[i][3]=ksel[2*i+1]>>2&3;}
  for(size_t i=0;i<m.st.size();i++){auto&s=m.st[i];u32 t=tref[i/2]>>(i&1?12:0),k=ksel[i/2];s.map=t&7;s.coord=t>>3&7;s.tex=t>>6&1;s.ras=t>>7&7;s.kc=k>>(i&1?14:4)&31;s.ka=k>>(i&1?19:9)&31;}
  return m; }
inline std::shared_ptr<Model> readModel(const Rd&r,size_t o){
  auto M=std::make_shared<Model>();int ver=r.i(o+8);M->version=ver;if(ver<8||ver>11)throw Bad("This model version isn't supported.");int ns=ver>=10?14:11;
  auto sec=[&](int i){u32 v=r.w(o+0x10+4*i);return v?dict(r,o+v):Dict();}; int sh=ver>=10?2:0; if(ver==8)sh=0;
  Dict defs=sec(0),bones=sec(1),vs=sec(2),ns_=sec(3),cs=sec(4),us=sec(5),ms=sec(6+sh),os=sec(8+sh); size_t info=o+0x10+4*ns+4; 
  std::map<size_t,int> bi;for(size_t i=0;i<bones.size();i++)bi[bones[i].second]=(int)i;
  for(auto&q:bones){Bone b;b.name=q.first;size_t p=q.second;b.flags=r.w(p+0x14);b.visible=b.flags&0x100;for(int i=0;i<3;i++){b.s[i]=r.f(p+0x20+4*i);b.r[i]=r.f(p+0x2C+4*i);b.t[i]=r.f(p+0x38+4*i);}for(int i=0;i<12;i++){b.world.m[i]=r.f(p+0x70+4*i);b.inv.m[i]=r.f(p+0xA0+4*i);}int pa=r.i(p+0x5C);if(pa){auto f=bi.find(p+pa);if(f!=bi.end())b.parent=f->second;}M->bone.push_back(b);}
  std::vector<int> node;{size_t t=info+r.w(info+0x24);u32 n=r.w(t);if(n>20000)throw Bad("The bone table is damaged.");for(u32 i=0;i<n;i++)node.push_back(r.i(t+4+4*i));}M->node=node;
  auto mtx=[&](int n)->const Mtx*{if(n<0||n>=(int)node.size())return nullptr;int b=node[n];return b<0||b>=(int)M->bone.size()?nullptr:&M->bone[b].world;};
  for(auto&q:ms){Mat m;try{m=readMat(r,q.second,ver);}catch(Bad&e){m.problem=e.what();m.st.clear();}m.name=q.first;M->mat.push_back(m);}
  std::map<int,Arr> cv,cn,cc,cu; M->obj.resize(os.size());
  for(auto&q:defs)if(q.first=="NodeMix"){size_t p=q.second;for(int g=0;g<100000;g++){u8 c=r.b(p);if(c==0){p++;continue;}if(c==3){int id=r.h(p+1),n=r.b(p+3);p+=4;auto&v=M->mix[id];for(int i=0;i<n;i++,p+=6)v.push_back({r.h(p),r.f(p+2)});continue;}if(c==5){p+=5;continue;}if(c==2){p+=5;continue;}break;}}
  for(auto&q:defs){bool op=q.first=="DrawOpa",xl=q.first=="DrawXlu";if(!op&&!xl)continue;size_t p=q.second;for(int g=0;g<100000;g++){u8 c=r.b(p);if(c==0){p++;continue;}if(c!=4)break;u32 mi=r.h(p+1),oi=r.h(p+3),b=r.h(p+5);int pr=r.b(p+7);p+=8;if(oi<M->obj.size()){auto&x=M->obj[oi];x.mat=mi<M->mat.size()?(int)mi:-1;x.bone=b<M->bone.size()?(int)b:-1;x.prio=pr;x.xlu=xl;x.drawn=true;x.seq=g;}}}
  for(size_t k=0;k<os.size();k++){ Obj&x=M->obj[k];x.name=os[k].first;x.index=(int)k;size_t ob=os[k].second; try{
    int nd=r.i(ob+8);u32 lo=r.w(ob+12),hi=r.w(ob+16);size_t a=ob+0x24+r.w(ob+0x2C),e=a+r.w(ob+0x28);x.hidden=r.w(ob+0x34)&2;r.at(a,e-a); int id[12];for(int i=0;i<12;i++)id[i]=(int16_t)r.h(ob+0x48+2*i);
    struct At{int kind,w;};std::vector<At> L;for(int i=0;i<9;i++)if(lo>>i&1)L.push_back({i?100:0,1}); auto add=[&](int kind,u32 t){if(t==1)throw Bad("It stores vertices directly, which isn't supported.");if(t)L.push_back({kind,t==2?1:2});}; add(1,lo>>9&3);bool nbt=false;u32 nt=lo>>11&3;
    Arr*av=nullptr,*an=nullptr,*ac[2]={},*au[8]={}; auto get=[&](std::map<int,Arr>&c,Dict&d,int i,int w)->Arr*{if(i<0||i>=(int)d.size())return nullptr;auto f=c.find(i);if(f!=c.end())return &f->second;Arr z;size_t p=d[i].second;if(w==0)z=floats(r,p,3,true);else if(w==1){z=floats(r,p,r.i(p+0x14)==1?9:3,false);}else if(w==2){int fm=r.i(p+0x18),st=r.b(p+0x1C);z.n=r.h(p+0x1E);z.c.resize(z.n*4);for(size_t j=0;j<z.n;j++)color1(r,p+r.w(p+8)+j*st,fm,&z.c[j*4]);}else z=floats(r,p,2,true);return &(c[i]=z);};
    av=get(cv,vs,id[0],0);if(nt){an=get(cn,ns_,id[1],1);size_t p=an?ns_[id[1]].second:0;nbt=an&&r.i(p+0x14)==2;if(nbt)for(int j=0;j<2;j++)add(99,nt);add(2,nt);if(nbt)std::swap(L[L.size()-1],L[L.size()-3]);} for(int i=0;i<2;i++)if(lo>>(13+2*i)&3){ac[i]=get(cc,cs,id[2+i],2);add(3+i,lo>>(13+2*i)&3);} for(int i=0;i<8;i++)if(hi>>(2*i)&3){au[i]=get(cu,us,id[4+i],3);add(5+i,hi>>(2*i)&3);}
    if(!av)throw Bad("It has no vertex list."); x.normals=an!=nullptr; int st=0;for(auto&q:L)st+=q.w; const Mtx*slot[64]={};const Mtx*one=mtx(nd);int sid[64];for(int&k:sid)k=-1;
    while(a<e){u8 c=r.b(a);if(c==0){a++;continue;}if(c==0x20){int n=r.h(a+1),s=(r.h(a+3)&0xFFF)/12;if(s<64){slot[s]=mtx(n);sid[s]=n;}a+=5;continue;}if(c==0x28||c==0x30||c==0x38){a+=5;continue;}if(c==0x08){a+=6;continue;}if(c==0x61){a+=5;continue;}if(c<0x80||c>=0xC0)throw Bad("Its drawing commands are damaged.");
      int pt=c&0xF8;u32 n=r.h(a+1);a+=3;r.at(a,(size_t)n*st);std::vector<Vert> q(n);std::vector<int> qn(n,nd);
      for(u32 i=0;i<n;i++){Vert&v=q[i];memset(&v,0,sizeof v);memset(v.c,255,8);v.n[1]=1;const Mtx*m=one;float tp[3]={},tn[3]={0,1,0};bool hasN=false;
        for(auto&t:L){u32 z=t.w==1?r.b(a):r.h(a);a+=t.w;if(t.kind==0){int s=(int)z/3;m=s<64?slot[s]:nullptr;qn[i]=s<64?sid[s]:-1;}else if(t.kind==1){if(z<av->n)for(int j=0;j<av->k;j++)tp[j]=av->v[z*av->k+j];}else if(t.kind==2){if(an&&z<an->n){for(int j=0;j<3;j++)tn[j]=an->v[z*an->k+j];hasN=true;}}else if(t.kind==3||t.kind==4){auto*q2=ac[t.kind-3];if(q2&&z<q2->n)memcpy(v.c[t.kind-3],&q2->c[z*4],4);}else if(t.kind>=5&&t.kind<13){auto*q2=au[t.kind-5];if(q2&&z<q2->n)for(int j=0;j<q2->k;j++)v.uv[t.kind-5][j]=q2->v[z*q2->k+j];}}
        static const Mtx I;if(!m)m=&I;m->pt(tp,v.p);if(hasN)m->dir(tn,v.n);}
      auto tri=[&](u32 i,u32 j,u32 k2){if(i<n&&j<n&&k2<n){x.v.push_back(q[i]);x.v.push_back(q[j]);x.v.push_back(q[k2]);x.node.push_back(qn[i]);x.node.push_back(qn[j]);x.node.push_back(qn[k2]);}};
      if(pt==0x90)for(u32 i=0;i+2<n;i+=3)tri(i,i+1,i+2);else if(pt==0x98)for(u32 i=0;i+2<n;i++)i&1?tri(i+1,i,i+2):tri(i,i+1,i+2);else if(pt==0xA0)for(u32 i=1;i+1<n;i++)tri(0,i,i+1);else if(pt==0x80||pt==0x88)for(u32 i=0;i+3<n;i+=4){tri(i,i+1,i+2);tri(i,i+2,i+3);}
    }
    M->tris+=x.v.size()/3; }catch(Bad&e){x.problem=e.what();x.v.clear();} }
  return M; }
// ------------------------------------------------ the archive tree
struct File{ std::unique_ptr<Node> root;Str warn;
  static const char*typeName(int t){static const char*n[]={"Unknown","Misc Data","Model Data","Texture Data","Animation Data","Scene Data","Type 6","Grouped Archive","Effect Data"};return t>=0&&t<9?n[t]:"Data";}
  Node*add(Node*p,Str name,Str kind){p->kids.emplace_back(new Node);auto n=p->kids.back().get();n->name=name;n->kind=kind;n->up=p;return n;}
  void note(const Str&s){if(warn.size()<1500)warn+="\n- "+s;}
  void open(const Buf&b,const Str&name){ root.reset(new Node);root->name=name;auto d=std::make_shared<Buf>(b);root->packed=b.size(); if(b.size()<16)throw Bad("The file is too small to be a Brawl archive.");if(isLz(b.data(),b.size()))*d=unlz(b.data(),b.size()); root->size=d->size();Rd r(*d); if(r.tag(0,"ARC\0")){root->kind="Archive";arc(root.get(),d,0);}else if(r.tag(0,"bres")){root->kind="BRRES";root->data=d;bres(root.get(),d);}else throw Bad("This isn't a Brawl .pac, .pcs or .brres file, or it is damaged."); textures(root.get()); }
  void arc(Node*p,std::shared_ptr<Buf> d,int depth){ Rd r(*d);p->data=d;u32 n=r.h(6);size_t o=0x40; if(depth>6)return; for(u32 i=0;i<n;i++){ if(o+0x20>r.n){note(p->name+" ends early, so some of its files are missing.");return;}
      int t=r.h(o),ix=r.h(o+2);u32 sz=r.w(o+4);auto x=add(p,Str(typeName(t))+" ["+std::to_string(ix)+"]","File");x->type=t;x->index=ix;x->group=r.b(o+8);x->redirect=(int16_t)r.h(o+10);x->packed=x->size=sz;if(sz>r.n-o-0x20){note(x->name+" is cut off.");return;}
      auto q=std::make_shared<Buf>(d->begin()+o+0x20,d->begin()+o+0x20+sz);o=(o+0x20+sz+31)&~(size_t)31; if(x->redirect>=0&&!sz)continue;
      if(isLz(q->data(),q->size())){try{*q=unlz(q->data(),q->size());x->size=q->size();}catch(Bad&){}} x->data=q;Rd z(*q);
      try{if(z.tag(0,"ARC\0")){x->kind="Archive";arc(x,q,depth+1);}else if(z.tag(0,"bres")){x->kind="BRRES";bres(x,q);}else if(q->size()>=4){Str k;for(int j=0;j<4;j++){u8 c=(*q)[j];if(c<'A'||c>'Z')break;k+=(char)c;}if(k.size()==4)x->kind=k;}}catch(Bad&e){note(x->name+": "+e.what());} } }
  void bres(Node*p,std::shared_ptr<Buf> d){ Rd r(*d); for(auto&g:dict(r,r.h(12)+8)){ auto&nm=g.first;Dict l=dict(r,g.second);if(nm=="3DModels(NW4R)"){for(auto&m:l){auto x=add(p,m.first,"Model");try{x->model=readModel(r,m.second);x->model->name=m.first;x->version=x->model->version;if(l.size()==1)p->name+="  "+m.first;}catch(Bad&e){x->model=std::make_shared<Model>();x->model->name=m.first;x->model->problem=e.what();}}continue;}
      static const std::map<Str,Str> K={{"Textures(NW4R)","Textures"},{"Palettes(NW4R)","Palettes"},{"AnmChr(NW4R)","Bone animations"},{"AnmVis(NW4R)","Visibility animations"},{"AnmClr(NW4R)","Colour animations"},{"AnmTexPat(NW4R)","Texture swap animations"},{"AnmTexSrt(NW4R)","Texture movement animations"},{"AnmShp(NW4R)","Shape animations"},{"AnmScn(NW4R)","Scenes"}};
      auto k=K.find(nm);auto f=add(p,k==K.end()?nm:k->second,"Folder");for(auto&m:l){auto x=add(f,m.first,nm=="Textures(NW4R)"?"Texture":nm=="Palettes(NW4R)"?"Palette":"Item");x->size=m.second;x->version=m.second?r.i(m.second+8):0;if(x->kind=="Texture")x->tex=std::make_shared<Tex>();} } }
  static const Node*holder(const Node*n){while(n&&!n->data)n=n->up;return n;}
  void textures(Node*n){ if(n->kind=="Texture"){ auto&t=*n->tex;t.name=n->name;auto h=holder(n);Rd r(*h->data);const Node*pal=nullptr;for(auto&f:h->kids)if(f->name=="Palettes")for(auto&q:f->kids)if(q->name==n->name)pal=q.get(); try{decodeTex(r,n->size,t,pal?&r:nullptr,pal?pal->size:0);}catch(Bad&e){t.problem=e.what();t.px.clear();} } for(auto&k:n->kids)textures(k.get()); }
  // the texture a model would use: same archive and group first, then anywhere in the file
  static void findTex(Node*n,const Str&nm,Node*from,Node*&best,int&score){ if(n->kind=="Texture"&&n->name==nm&&n->tex->px.size()){auto a=(Node*)holder(n),b=(Node*)holder(from);int s=1+(a->up==b->up?2:0)+(a->group==b->group?1:0)+(a==b?4:0);if(s>score){score=s;best=n;}} for(auto&k:n->kids)findTex(k.get(),nm,from,best,score); }
  Node*tex(const Str&nm,Node*from)const{Node*b=nullptr;int s=0;if(!nm.empty())findTex(root.get(),nm,from,b,s);return b;}
  static void each(Node*n,const std::function<void(Node*)>&f);
};
inline void File::each(Node*n,const std::function<void(Node*)>&f){f(n);for(auto&k:n->kids)each(k.get(),f);}
}
