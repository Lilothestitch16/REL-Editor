// Stand-ins for the parts of Brawl that a stage module expects: memory, files, models, animations, random numbers.
// The stage module and the game's shared module (sora_melee.rel) run for real on top of this.
#pragma once
#include "wii.hpp"
#include "anim.hpp"
#include <random>
#include <ctime>
#include <set>
namespace game { using wii::u64;
using wii::Cpu;using wii::Stop;using brawl::Node;typedef std::string Str;
struct AnmRes{int kind=0;Node*item=nullptr;int frames=1;bool loop=false;}; // kind 0 bone, 1 visibility, 2 colour, 3 texture swap, 4 texture movement, 5 shape
struct Track1{u32 res=0;float frame=0,rate=1;bool loop=false,bound=true;int n=1;}; struct Player{u32 anm[6]={};bool loop=false;}; // one gfModelAnimation
struct Inst{u32 posed=0;u32 scn=0,res=0,owner=0;Node*model=nullptr;float mtx[12]={1,0,0,0,0,1,0,0,0,0,1,0};u32 anim=0;bool alive=true;std::vector<brawl::Mtx> W;std::vector<u8> shown;bool visible=true;Node*clr=nullptr,*srt=nullptr;float clrF=0,srtF=0;};
struct Event{int frame;Str what;};
struct Game{
  Cpu c;wii::Loader ld;Rel stage,sora;brawl::File*F;Node*arc=nullptr;u32 st=0,frame=0;std::mt19937 rng{1};
  std::map<u32,std::function<void(Cpu&)>> fn;std::map<u32,Str> nm;std::map<u32,std::pair<u32,u32>> missing; // address -> count, last caller
  std::map<std::pair<int,int>,u32> files;std::map<u32,Node*> bresAt;struct Mdl{Node*n;u32 size;};std::map<u32,Mdl> mdlAt;std::map<u32,AnmRes> anmAt;struct ResF{Node*n;std::map<Str,std::vector<u32>> g;};std::map<u32,ResF> resAt;
  std::vector<Inst> inst;std::map<u32,Player> play;std::map<u32,Track1> anmObj;std::vector<u32> tasks;std::set<u32> hidden;std::vector<Event> events;std::map<u32,Str> dynNames;
  u32 vtScn=0,vtAnm=0,vtPar=0,zero=0,app=0;int variant=0;bool hazardsOff=false;
  u32&R(int i){return c.r[i];} double&Fr(int i){return c.f0[i];} void ret(u32 v){c.r[3]=v;} void retf(double v){c.f0[1]=c.f1[1]=(float)v;}
  u32 S(u32 o)const{return ld.mods.at(27).sec[1]+o;} // address in sora_melee's code
  void def(u32 a,const char*n,std::function<void(Cpu&)> f){fn[a]=f;nm[a]=n;}
  Inst*byScn(u32 a){for(auto&i:inst)if(i.scn==a&&i.alive)return &i;return nullptr;}
  u32 native(u32 slot,const char*n,std::function<void(Cpu&)> f){u32 a=0x80001000+slot*4;def(a,n,f);return a;}
  Str where(u32 a){for(auto&m:ld.mods)for(size_t i=0;i<m.second.sec.size();i++)if(m.second.sec[i]&&a>=m.second.sec[i]&&a<m.second.sec[i]+m.second.size[i])return fmt("%u:%u+%X",m.first,(u32)i,a-m.second.sec[i]);return fmt("%08X",a);}
  // ---- files
  u32 put(Node*n){ auto&d=*n->data;u32 a=c.alloc((u32)d.size(),32);memcpy(c.p(a,(u32)d.size()),d.data(),d.size());if(n->kind=="BRRES"){bresAt[a]=n;index(a,n);}return a; }
  void index(u32 a,Node*n){ brawl::Rd r(*n->data);ResF f;f.n=n;static const char*K[]={"AnmChr(NW4R)","AnmVis(NW4R)","AnmClr(NW4R)","AnmTexPat(NW4R)","AnmTexSrt(NW4R)","AnmShp(NW4R)"};static const char*T[]={"Bone animations","Visibility animations","Colour animations","Texture swap animations","Texture movement animations","Shape animations"};
    for(auto&g:brawl::dict(r,r.h(12)+8)){auto l=brawl::dict(r,g.second);std::vector<u32> v;for(auto&e:l)v.push_back(a+(u32)e.second);f.g[g.first]=v;
      if(g.first=="3DModels(NW4R)")for(size_t i=0;i<l.size();i++)for(auto&k:n->kids)if(k->model&&k->name==l[i].first)mdlAt[v[i]]={k.get(),r.w(l[i].second+4)};
      if(g.first=="AnmScn(NW4R)")for(size_t i=0;i<l.size();i++)for(auto&k:n->kids)if(k->name=="Scenes")for(auto&x:k->kids)if(x->name==l[i].first)sceneAt[v[i]]=x.get();
      for(int t=0;t<6;t++)if(g.first==K[t])for(size_t i=0;i<l.size();i++){AnmRes q;q.kind=t;for(auto&k:n->kids)if(k->name==T[t])for(auto&x:k->kids)if(x->name==l[i].first)q.item=x.get();size_t o=l[i].second;int ver=r.i(o+8);int h=t==0?(ver>=5?0x20:0x1C):t==1?(ver>=4?0x20:0x1C):t==2?(ver>=4?0x20:0x1C):t==3?(ver>=4?0x30:0x2C):t==4?(ver>=5?0x20:0x1C):0x20;q.frames=std::max<int>(1,r.h(o+h));q.loop=r.w(o+h+(t==4?8:4))==1;anmAt[v[i]]=q;} }
    resAt[a]=f; }
  u32 file(int type,int idx){ auto k=std::make_pair(type,idx);auto i=files.find(k);if(i!=files.end())return i->second;u32 a=0;if(arc)for(auto&n:arc->kids)if(n->type==type&&n->index==idx&&n->data){a=put(n.get());break;}return files[k]=a; }
  const std::vector<u32>&grp(u32 res,const char*n){static const std::vector<u32> e;auto i=resAt.find(res);if(i==resAt.end())return e;auto j=i->second.g.find(n);return j==i->second.g.end()?e:j->second;}
  // ---- bones of a model in memory
  std::vector<std::pair<Str,u32>> bones(u32 res){ std::vector<std::pair<Str,u32>> o;if(!res||!mdlAt.count(res))return o;u32 d=c.rd(res+0x14);if(!d)return o;d+=res;u32 n=c.rd(d+4);for(u32 i=1;i<=n&&i<2000;i++){u32 e=d+8+16*i;u32 s=c.rd(e+8),p=c.rd(e+12);o.push_back({s?c.str(d+s):Str(),p?d+p:0});}return o; }
  std::map<Node*,std::shared_ptr<brawl::Chr>> chrs;std::map<Node*,std::shared_ptr<brawl::Vis>> viss;
  brawl::Chr*chr(Node*n){auto&p=chrs[n];if(!p){try{auto h=brawl::File::holder(n);p=brawl::readChr(brawl::Rd(*h->data),n->size);}catch(brawl::Bad&){p=std::make_shared<brawl::Chr>();}}return p.get();}
  brawl::Vis*vis(Node*n){auto&p=viss[n];if(!p){try{auto h=brawl::File::holder(n);p=brawl::readVis(brawl::Rd(*h->data),n->size);}catch(brawl::Bad&){p=std::make_shared<brawl::Vis>();}}return p.get();}
  Node*scene=nullptr;float sceneF=0;std::map<u32,Node*> sceneAt; // the lighting the module chose
  u32 cbLocal=0;static const u32 vtAnmBase=0x80001000+0x80*4;void poseAll();void poseOne(Inst&);
  bool worldOf(Inst&i,int b,float*m){if(i.W.empty())poseOne(i);if(b<0||b>=(int)i.W.size())return false;memcpy(m,i.W[b].m,48);return true;}
  void log(const Str&s){if(events.size()<4000)events.push_back({(int)frame,s});}
  Track1*track(u32 o){auto i=anmObj.find(o);return i==anmObj.end()?nullptr:&i->second;}
  u32 newAnm(u32 res){u32 o=c.alloc(0x60);c.wr(o,vtAnm);c.wr(o+0x2C,res);Track1 t;t.res=res;auto i=anmAt.find(res);if(i!=anmAt.end()){t.n=i->second.frames;t.loop=i->second.loop;}anmObj[o]=t;return o;}
  // run f on every animation a player holds; order in memory: visibility, bones, texture swap, texture movement, colour, shape
  void each(u32 a,const std::function<void(Track1&,int)>&f){if(!play.count(a))return;for(int k=0;k<6;k++)if(auto*t=track(c.rd(a+8+4*k)))f(*t,k);}
  Track1*lead(u32 a){Track1*m=nullptr;int bk=9;static const int pr[]={1,0,2,3,4,5};each(a,[&](Track1&t,int k){if(pr[k]<bk){bk=pr[k];m=&t;}});return m;}
  void setup(); void boot(); void tick();
};
inline void Game::setup(){
  auto&g=*this; auto nop=[](Cpu&){};
  // C runtime
  for(int i=14;i<32;i++){def(0x803F12EC+4*(i-14),"_savegpr",[i](Cpu&c){for(int q=i;q<32;q++)c.wr(c.r[11]-4*(32-q),c.r[q]);});def(0x803F1338+4*(i-14),"_restgpr",[i](Cpu&c){for(int q=i;q<32;q++)c.r[q]=c.rd(c.r[11]-4*(32-q));});
    def(0x803F1254+4*(i-14),"_savefpr",[i](Cpu&c){for(int q=i;q<32;q++)c.wrd(c.r[11]-8*(32-q),c.f0[q]);});def(0x803F12A0+4*(i-14),"_restfpr",[i](Cpu&c){for(int q=i;q<32;q++)c.f0[q]=c.f1[q]=c.rdd(c.r[11]-8*(32-q));});}
  auto nw=[&g](Cpu&c){c.r[3]=c.alloc(c.r[3]);}; def(0x8000C8B8,"new",nw);def(0x8000C8CC,"new[]",nw);def(0x8000C8C8,"delete",nop);def(0x8000C8DC,"delete[]",nop);def(0x80024430,"heap",[](Cpu&c){c.r[3]=0x80002F00;});def(0x80024A4C,"free",nop);
  def(0x8000443C,"memset",[](Cpu&c){u32 n=c.r[5];if(n&&n<0x1000000)memset(c.p(c.r[3],n),c.r[4],n);});def(0x80004338,"memcpy",[](Cpu&c){u32 n=c.r[5];if(n&&n<0x1000000)memmove(c.p(c.r[3],n),c.p(c.r[4],n),n);});
  def(0x803F0BDC,"construct array",[](Cpu&c){u32 a=c.r[3],f=c.r[4],z=c.r[6],n=c.r[7];if(f)for(u32 i=0;i<n&&i<4096;i++)c.call(f,{a+i*z,(u32)-1});c.r[3]=a;}); def(0x803F0F44,"dynamic_cast",[](Cpu&c){});
  def(0x803FA3FC,"strstr/strcmp",[](Cpu&c){auto a=c.str(c.r[3]),b=c.str(c.r[4]);auto p=a.find(b);c.r[3]=p==Str::npos?0:c.r[3]+(u32)p;}); def(0x803FA518,"strncmp",[](Cpu&c){auto a=c.str(c.r[3]),b=c.str(c.r[4]);c.r[3]=(u32)strncmp(a.c_str(),b.c_str(),c.r[5]);});
  // random numbers and maths
  def(0x8003FB64,"randf",[&g](Cpu&){g.retf((g.rng()&0xFFFFFF)/16777216.0);}); def(0x8003FC7C,"randi",[&g](Cpu&c){u32 n=c.r[3];c.r[3]=n?g.rng()%n:0;});
  def(0x801622C4,"sin",[&g](Cpu&){g.retf(sin(g.Fr(1)*3.14159265358979/128));}); def(0x8016232C,"cos",[&g](Cpu&){g.retf(cos(g.Fr(1)*3.14159265358979/128));});
  // application: frame speed
  def(0x8004E94C,"frame delta",[&g](Cpu&){g.retf(1);});
  // files
  def(0x80015DDC,"get file",[&g](Cpu&c){c.r[3]=c.r[4]<100?g.file(c.r[4],c.r[5]):0;});
  def(0x8015BBF4,"parameter reader",[&g](Cpu&c){u32 d=c.r[3],o=c.alloc(0x20);c.wr(o,g.vtPar);c.wr(o+4,d);u32 q=c.alloc(8);c.wr(q,c.rd(d));c.wr(o+8,d);c.r[3]=o;});
  def(0x8018E5D4,"bind",[](Cpu&c){c.r[3]=1;}); def(0x8018EA08,"init",nop);
  auto cnt=[&g](const char*n){return [&g,n](Cpu&c){c.r[3]=(u32)g.grp(c.rd(c.r[3]),n).size();};}; auto get=[&g](const char*n){return [&g,n](Cpu&c){auto&v=g.grp(c.rd(c.r[3]),n);c.r[3]=c.r[4]<v.size()?v[c.r[4]]:0;};};
  def(0x8018D2A4,"models",cnt("3DModels(NW4R)"));def(0x8018D20C,"model",get("3DModels(NW4R)"));def(0x8018E270,"scene",[&g](Cpu&c){auto&v=g.grp(c.rd(c.r[3]),"AnmScn(NW4R)");u32 a=c.r[4]<v.size()?v[c.r[4]]:0;if(a){g.scene=g.sceneAt[a];g.sceneF=0;}c.r[3]=a;});def(0x8018E588,"scenes",cnt("AnmScn(NW4R)"));
  def(0x8018D770,"bone anims",cnt("AnmChr(NW4R)"));def(0x8018D6D8,"bone anim",get("AnmChr(NW4R)")); def(0x8018D978,"vis anims",cnt("AnmVis(NW4R)"));def(0x8018D8E0,"vis anim",get("AnmVis(NW4R)")); def(0x8018DB80,"colour anims",cnt("AnmClr(NW4R)"));def(0x8018DAE8,"colour anim",get("AnmClr(NW4R)")); def(0x8018DD88,"swap anims",cnt("AnmTexPat(NW4R)"));def(0x8018DCF0,"swap anim",get("AnmTexPat(NW4R)")); def(0x8018DF90,"move anims",cnt("AnmTexSrt(NW4R)"));def(0x8018DEF8,"move anim",get("AnmTexSrt(NW4R)"));
  // bones
  auto find=[&g](u32 res,const Str&n)->u32{for(auto&b:g.bones(res))if(b.first==n)return b.second;return 0;};
  def(0x8018ED10,"bone by name",[&g,find](Cpu&c){c.r[3]=c.r[4]?find(c.rd(c.r[3]),c.str(c.r[4])):0;}); def(0x8018EDA4,"bone by name",[&g,find](Cpu&c){auto b=g.bones(c.rd(c.r[3]));c.r[3]=c.r[4]<b.size()?b[c.r[4]].second:0;}); fn[0x8018EDF8]=fn[0x8018EDA4];nm[0x8018EDF8]="bone by number"; def(0x8018EE4C,"bone count",[&g](Cpu&c){c.r[3]=(u32)g.bones(c.rd(c.r[3])).size();});
  def(0x8002D8B8,"new task",[&g](Cpu&c){g.tasks.push_back(c.r[3]);});
  // what the callback may do to a bone: cbLocal holds scale, rotation, translation, then a whole matrix and its switch
  auto vec=[&g](int at,bool put){return [&g,at,put](Cpu&c){for(int i=0;i<3;i++)put?c.wf(c.r[3]+at+4*i,c.rf(c.r[4]+4*i)):c.wf(c.r[4]+4*i,c.rf(c.r[3]+at+4*i));};};
  def(0x8019597C,"set scale",vec(0,true));def(0x80195A14,"set rotation",vec(12,true));def(0x80195B54,"set position",vec(24,true));def(0x801956CC,"get scale",vec(0,false));def(0x80195708,"get rotation",vec(12,false));def(0x8019589C,"get position",vec(24,false));def(0x80195BD8,"set matrix",[](Cpu&c){for(int i=0;i<12;i++)c.wf(c.r[3]+36+4*i,c.rf(c.r[4]+4*i));c.wr(c.r[3]+84,1);});
  def(0x801AFAAC,"enable callback",nop);def(0x801AF9F4,"calc",nop);def(0x80019C10,"in view",[](Cpu&c){c.r[3]=1;});
  def(0x8003DB58,"1/sqrt",[&g](Cpu&){double v=g.Fr(1);g.retf(v>0?1/sqrt(v):0);}); def(0x8003E35C,"identity",[](Cpu&c){for(int i=0;i<12;i++)c.wf(c.r[3]+4*i,i%5==0?1.f:0.f);});
  auto gm=[](Cpu&c,u32 a){brawl::Mtx m;for(int i=0;i<12;i++)m.m[i]=c.rf(a+4*i);return m;};auto pm=[](Cpu&c,u32 a,const brawl::Mtx&m){for(int i=0;i<12;i++)c.wf(a+4*i,m.m[i]);};
  def(0x8003EE18,"matrix to angles",[gm](Cpu&c){auto m=gm(c,c.r[3]);for(int j=0;j<3;j++){float l=sqrtf(m.m[j]*m.m[j]+m.m[4+j]*m.m[4+j]+m.m[8+j]*m.m[8+j]);if(l>0)for(int i=0;i<3;i++)m.m[i*4+j]/=l;}float y=asinf(std::max(-1.f,std::min(1.f,-m.m[8]))),x,z;if(fabsf(m.m[8])<.99999f){x=atan2f(m.m[9],m.m[10]);z=atan2f(m.m[4],m.m[0]);}else{x=atan2f(-m.m[6],m.m[5]);z=0;}c.wf(c.r[4],x);c.wf(c.r[4]+4,y);c.wf(c.r[4]+8,z);});
  def(0x8003E6DC,"matrix to scale",[gm](Cpu&c){auto m=gm(c,c.r[3]);for(int j=0;j<3;j++)c.wf(c.r[4]+4*j,sqrtf(m.m[j]*m.m[j]+m.m[4+j]*m.m[4+j]+m.m[8+j]*m.m[8+j]));});
  def(0x8003E828,"scale matrix",[gm,pm](Cpu&c){auto m=gm(c,c.r[3]);for(int j=0;j<3;j++){float s=c.rf(c.r[4]+4*j);for(int i=0;i<3;i++)m.m[i*4+j]*=s;}pm(c,c.r[5],m);});
  def(0x8003E5B4,"copy matrix",[gm,pm](Cpu&c){(void)gm;(void)pm;});
  auto rot=[](float x,float y,float z){brawl::Srt q;const float D=180/3.14159265f;q.r[0]=x*D;q.r[1]=y*D;q.r[2]=z*D;return brawl::rotTrans(q);};
  def(0x8003F074,"set angles",[gm,pm,rot](Cpu&c){auto m=gm(c,c.r[3]);auto n=rot((float)c.f0[1],(float)c.f0[2],(float)c.f0[3]);for(int i=0;i<3;i++)n.m[i*4+3]=m.m[i*4+3];pm(c,c.r[3],n);});
  for(int k=0;k<3;k++){ def(0x8003E87C+k*0x9C,"turn",[gm,pm,rot,k](Cpu&c){float v[3]={};v[k]=(float)c.f0[1];pm(c,c.r[3],brawl::mul(gm(c,c.r[3]),rot(v[0],v[1],v[2])));}); def(0x8003EA9C+k*0xAC,"turn about the origin",[gm,pm,rot,k](Cpu&c){float v[3]={};v[k]=(float)c.f0[1];pm(c,c.r[3],brawl::mul(rot(v[0],v[1],v[2]),gm(c,c.r[3])));}); }
  def(0x8003F4F8,"multiply",[gm,pm](Cpu&c){pm(c,c.r[5],brawl::mul(gm(c,c.r[3]),gm(c,c.r[4])));}); def(0x8003F03C,"set place",[](Cpu&c){for(int i=0;i<3;i++)c.wf(c.r[3]+16*i+12,(float)c.f0[1+i]);}); def(0x8003EA50,"move",[](Cpu&c){for(int i=0;i<3;i++)c.wf(c.r[3]+16*i+12,c.rf(c.r[3]+16*i+12)+c.rf(c.r[4]+4*i));});
  for(u32 a:{0x8003E418u,0x8003E3BCu})def(a,"transform point",[gm,a](Cpu&c){auto m=gm(c,c.r[3]);float v[3],o[3];for(int i=0;i<3;i++)v[i]=c.rf(c.r[4]+4*i);for(int i=0;i<3;i++)o[i]=m.m[4*i]*v[0]+m.m[4*i+1]*v[1]+m.m[4*i+2]*v[2]+m.m[4*i+3];for(int i=0;i<3;i++)c.wf(c.r[5]+4*i,o[i]);});
  def(0x8003FEA4,"sin and cos",[](Cpu&c){double v=c.f0[1];c.wf(c.r[3],(float)sin(v));c.wf(c.r[4],(float)cos(v));}); def(0x80162384,"sin and cos",[](Cpu&c){double v=c.f0[1]*3.14159265358979/128;c.wf(c.r[3],(float)sin(v));c.wf(c.r[4],(float)cos(v));}); def(0x80162540,"atan2",[&g](Cpu&){g.retf(atan2(g.Fr(1),g.Fr(2))*128/3.14159265358979);});
  def(0x8003DE70,"normalize",[&g](Cpu&c){float v[3];for(int i=0;i<3;i++)v[i]=c.rf(c.r[3]+4*i);float l=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);if(l>0)for(int i=0;i<3;i++)c.wf(c.r[3]+4*i,v[i]/l);g.retf(l);}); def(0x8003DB08,"sqrt",[&g](Cpu&){double v=g.Fr(1);g.retf(v>0?sqrt(v):0);});
  def(0x8003FFC4,"curve",[](Cpu&c){float t=(float)c.f0[1],u=1-t,w[4]={u*u*u,3*u*u*t,3*u*t*t,t*t*t},o[3]={};for(int k=0;k<4;k++)for(int i=0;i<3;i++)o[i]+=w[k]*c.rf(c.r[3]+12*k+4*i);for(int i=0;i<3;i++)c.wf(c.r[4]+4*i,o[i]);});
  def(0x801EC8DC,"scale matrix",[gm,pm](Cpu&c){auto m=gm(c,c.r[3]);for(int i=0;i<3;i++)for(int j=0;j<4;j++)m.m[i*4+j]*=(float)c.f0[1+i];pm(c,c.r[4],m);});
  def(0x80139570,"paths: offsets to addresses",[](Cpu&c){u32 b=c.r[3],n=c.rd(b),e=c.rd(b+4);if(n>256||e>=0x80000000)return;c.wr(b+4,b+e);for(u32 i=0;i<n;i++){u32 q=b+e+0x40*i,o=c.rd(q+4);if(o<0x80000000)c.wr(q+4,b+o);}});
  def(0x803F11F8,"to whole number",[](Cpu&c){double v=c.f0[1];c.r[3]=v>0?(v<4294967295.0?(u32)v:~0u):0;}); def(0x803F0CD4,"delete array",nop); def(0x803FC704,"atoi",[](Cpu&c){c.r[3]=(u32)atoi(c.str(c.r[3]).c_str());});
  def(0x803FCB50,"itoa",[](Cpu&c){int v=(int)c.r[3];u32 b=c.r[5],o=c.r[4];if(b<2||b>36)b=10;u32 n=v<0&&b==10?0u-(u32)v:(u32)v;Str s;do s.insert(s.begin(),"0123456789abcdefghijklmnopqrstuvwxyz"[n%b]);while(n/=b);if(v<0&&b==10)s="-"+s;for(size_t i=0;i<=s.size();i++)c.wb(o+(u32)i,i<s.size()?(u8)s[i]:0);c.r[3]=o;});
  // the console's clock: stages that change with the time of day follow the PC's
  def(0x801E1B34,"time",[](Cpu&c){c.r[3]=c.r[4]=0;}); def(0x801E1D80,"calendar",[](Cpu&c){time_t n=time(nullptr);tm*l=localtime(&n);int v[10]={};if(l){int q[8]={l->tm_sec,l->tm_min,l->tm_hour,l->tm_mday,l->tm_mon,l->tm_year+1900,l->tm_wday,l->tm_yday};memcpy(v,q,sizeof q);}for(int i=0;i<10;i++)c.wr(c.r[5]+4*i,(u32)v[i]);});
  for(u32 a:{0x800282F4u,0x8002831Cu})def(a,"set loop",[&g](Cpu&c){bool l=c.r[4]!=0;g.each(c.r[3],[&](Track1&t,int){auto q=g.anmAt.find(t.res);if(q!=g.anmAt.end()&&q->second.item&&(q->second.kind==1||q->second.kind==4))t.loop=l;});});
  def(0x801EC868,"move matrix",[gm,pm](Cpu&c){auto m=gm(c,c.r[3]);for(int i=0;i<3;i++)m.m[i*4+3]+=(float)c.f0[1+i];pm(c,c.r[4],m);}); def(0x801EC1B8,"multiply",[gm,pm](Cpu&c){pm(c,c.r[5],brawl::mul(gm(c,c.r[3]),gm(c,c.r[4])));});
  def(0x801629AC,"rotation",[pm](Cpu&c){brawl::Srt q;for(int i=0;i<3;i++)q.r[i]=(float)c.f0[1+i]*360/256;pm(c,c.r[3],brawl::rotTrans(q));});
  def(0x801AAF90,"get model matrix",[&g,pm](Cpu&c){brawl::Mtx m;if(auto*i=g.byScn(c.r[3]))memcpy(m.m,i->mtx,48);pm(c,c.r[5],m);}); def(0x801AAF04,"set model matrix",[&g,gm](Cpu&c){if(auto*i=g.byScn(c.r[3]))memcpy(i->mtx,gm(c,c.r[5]).m,48);});
  for(u32 a:{0x8005FC5Cu,0x8005FCF4u})def(a,"effect",[&g](Cpu&c){g.log(fmt("effect 0x%X",c.r[4]));c.r[3]=1;});
  for(u32 a:{0x801AB0B8u,0x801AB038u,0x8005F708u,0x8005F72Cu,0x8005F774u,0x800602B0u,0x80060340u,0x800603D0u,0x80079660u,0x800777DCu,0x800778CCu,0x8007798Cu,0x80079794u,0x8011097Cu,0x801109ACu,0x80110B98u,0x80110C40u,0x8009CEA8u,0x8009D014u,0x8009CF04u,0x801B0820u,0x801B096Cu,0x801971D0u,0x8000D2E0u,0x8000D090u,0x8000D10Cu,0x80060C54u,0x80043D20u})def(a,"ignored",nop);
  {static const u32 dt[]={0x80027948,0x800278B0,0x800279E0,0x80027A78,0x80027B10};for(int k=0;k<5;k++)def(dt[k],"detach animation",[&g,k](Cpu&c){g.each(c.r[3],[&](Track1&t,int q){if(q==k)t.bound=false;});});}
  def(0x803FA340,"strncpy",[](Cpu&c){auto s=c.str(c.r[4]);for(u32 i=0;i<c.r[5]&&i<256;i++)c.wb(c.r[3]+i,i<s.size()?(u8)s[i]:0);}); def(0x803FA280,"strcpy",[](Cpu&c){auto s=c.str(c.r[4]);for(u32 i=0;i<=s.size();i++)c.wb(c.r[3]+i,i<s.size()?(u8)s[i]:0);});
  def(0x803F0640,"strlen",[](Cpu&c){c.r[3]=(u32)c.str(c.r[3]).size();}); def(0x803F0A1C,"new array",[](Cpu&c){u32 b=c.r[3],f=c.r[4],z=c.r[6],n=c.r[7];if(!b)return;c.wr(b,z);c.wr(b+4,n);b+=16;if(f)for(u32 i=0;i<n&&i<4096;i++)c.call(f,{b+i*z,(u32)-1});c.r[3]=b;});
  def(0x803F89FC,"sprintf",[](Cpu&c){Str f=c.str(c.r[4]),o;int a=5;for(size_t i=0;i<f.size();i++){if(f[i]!='%'){o+=f[i];continue;}Str s="%";while(++i<f.size()&&!isalpha((unsigned char)f[i]))s+=f[i];if(i>=f.size())break;char k=f[i];if(k=='%'){o+='%';continue;}u32 v=a<11?c.r[a++]:0;if(k=='s')o+=c.str(v);else if(strchr("dixXuc",k))o+=fmt((s+k).c_str(),v);}for(size_t i=0;i<=o.size();i++)c.wb(c.r[3]+(u32)i,i<o.size()?(u8)o[i]:0);c.r[3]=(u32)o.size();});
  def(0x8005F7A4,"effect",[&g](Cpu&c){g.log(fmt("effect 0x%X",c.r[4]));c.r[3]=1;});def(0x800742B0,"sound",[&g](Cpu&c){g.log(fmt("sound 0x%X",c.r[4]));c.r[3]=1;});def(0x80079718,"sound",[&g](Cpu&c){g.log(fmt("sound 0x%X",c.r[4]));c.r[3]=1;});
  // scene models
  def(0x801B0B40,"make scene model",[&g](Cpu&c){ u32 res=c.rd(c.r[5]);u32 o=c.alloc(0x200);c.wr(o,g.vtScn);c.wr(o+0xE8,res);Inst i;i.scn=o;i.res=res;auto m=g.mdlAt.find(res);if(m!=g.mdlAt.end())i.model=m->second.n;g.inst.push_back(i);c.r[3]=o; });
  auto mkAnim=[&g](Cpu&c){ u32 a=c.r[3],rf=c.rd(c.r[4]);c.wr(a,rf);auto&p=g.play[a]=Player();static const char*K[]={"AnmVis(NW4R)","AnmChr(NW4R)","AnmTexPat(NW4R)","AnmTexSrt(NW4R)","AnmClr(NW4R)","AnmShp(NW4R)"};
    (void)p;for(int k=0;k<6;k++){auto&v=g.grp(rf,K[k]);c.wr(a+8+4*k,v.empty()?0:g.newAnm(v[0]));}c.r[3]=a; }; def(0x80027C40,"make animation player",mkAnim);def(0x80027FA4,"make animation player",mkAnim);
  def(0x80027610,"attach player",[&g](Cpu&c){if(auto*i=g.byScn(c.r[3]))i->anim=c.r[4];g.each(c.r[4],[](Track1&t,int){t.bound=true;});});
  def(0x80028498,"set frame",[&g](Cpu&c){float f=(float)c.f0[1];g.each(c.r[3],[&](Track1&t,int){t.frame=f;});}); def(0x8002858C,"get frame",[&g](Cpu&c){auto*t=g.lead(c.r[3]);g.retf(t?t->frame:0);});
  def(0x80028278,"set loop",[&g](Cpu&c){bool l=c.r[4]!=0;g.each(c.r[3],[&](Track1&t,int){t.loop=l;});}); def(0x80028394,"set colour loop",[&g](Cpu&c){bool l=c.r[4]!=0;g.each(c.r[3],[&](Track1&t,int k){if(k==4)t.loop=l;});});
  def(0x80028650,"set speed",[&g](Cpu&c){float f=(float)c.f0[1];g.each(c.r[3],[&](Track1&t,int){t.rate=f;});}); def(0x800283BC,"frame count",[&g](Cpu&c){auto*t=g.lead(c.r[3]);c.r[3]=t?t->n:1;}); def(0x8002836C,"set blend",nop);
  auto mkObj=[&g](Cpu&c){u32 res=c.rd(c.r[5]);if(!g.anmAt.count(res)){res=c.rd(c.r[4]);}c.r[3]=g.newAnm(res);}; for(u32 a:{0x8019AED4u,0x80197DA8u,0x801976C8u,0x80198A70u,0x801993E0u})def(a,"make animation",mkObj);
  // The game works out an object's bones right after the object's own update, so things attached to it later in the same frame get its new place.
  def(0x8000100C,"work out bones",[&g](Cpu&c){if(c.r[4]!=1)return;auto*i=g.byScn(c.r[3]);if(!i||!i->model||!i->alive)return;i->posed=g.frame+1;g.poseOne(*i);});
  def(0x8019D8D8,"destroy",[&g](Cpu&c){if(auto*i=g.byScn(c.r[3]))i->alive=false;});
  def(0x801AEF80,"bone matrix",[&g](Cpu&c){ u32 scn=c.r[3],o=c.r[4],kind=c.r[5],b=c.r[6];(void)kind;float m[12]={1,0,0,0,0,1,0,0,0,0,1,0};auto*i=g.byScn(scn);bool ok=i&&g.worldOf(*i,(int)b,m);for(int k=0;k<12;k++)c.wf(o+4*k,m[k]);c.r[3]=ok; });
}
inline void Game::boot(){
  auto&g=*this; for(auto&n:F->root->kids)if(n->type==1&&n->index==1&&n->kind=="Archive")arc=n.get();if(!arc){arc=F->root.get();}
  ld.place(c,stage);ld.place(c,sora);ld.link(c,stage);ld.link(c,sora);c.codeLo=0x80600000;c.codeHi=ld.next;
  c.native=[&g](Cpu&c){ u32 a=c.pc;c.pc=c.lr;auto i=g.fn.find(a);if(i!=g.fn.end()){u32 back=c.lr;i->second(c);c.pc=back;return;}auto&m=g.missing[a];m.first++;m.second=c.lr;c.r[3]=0; };
  setup(); auto table=[&](const char*what,int base){u32 t=c.alloc(0x200);for(int k=2;k<0x80;k++){u32 a=0x80001000+(base+k)*4;c.wr(t+4*k,a);nm[a]=fmt("%s slot %X",what,4*k);}return t;}; vtScn=table("scene model",0);vtAnm=table("animation",0x80);vtPar=table("parameters",0x100);
  def(0x80001000+(0x100+5)*4,"parameter data",[](Cpu&c){u32 d=c.rd(c.r[3]+4);c.r[3]=d?d+0x14:0;}); 
  // the application object: speeds, stage variant, hazard switch
  app=c.alloc(0x100);c.wr(0x805A00E0,app);u32 sp=c.alloc(0x40),sel=c.alloc(0x100);for(int i=0;i<12;i+=4)c.wf(sp+i,1);c.wr(app+0x44,sp);c.wr(app+8,sel);c.wb(sel+0x1C,variant);if(hazardsOff)c.wb(sel+0x29,0x20);
  def(vtAnmBase+0x1C,"set frame",[&g](Cpu&c){if(auto*t=g.track(c.r[3]))t->frame=(float)c.f0[1];}); def(vtAnmBase+0x20,"get frame",[&g](Cpu&c){auto*t=g.track(c.r[3]);g.retf(t?t->frame:0);}); def(vtAnmBase+0x28,"set speed",[&g](Cpu&c){if(auto*t=g.track(c.r[3]))t->rate=(float)c.f0[1];}); def(vtAnmBase+0x2C,"get speed",[&g](Cpu&c){auto*t=g.track(c.r[3]);g.retf(t?t->rate:1);}); def(vtAnmBase+0x30,"bind",[](Cpu&){});
  cbLocal=c.alloc(0x80);c.hook(S(0x26022C),[&g](Cpu&c){if(c.r[4]&255)g.hidden.erase(c.r[3]);else g.hidden.insert(c.r[3]);});
  // find the class that makes the stage
  Index x;x.build(stage,nullptr);u32 mk=0;auto&me=ld.mods[stage.id()];for(auto&k:x.cls)if(k.name.find("stClassInfoImpl<")==0&&k.name.find(", ")!=Str::npos)mk=c.rd(me.sec[k.vsec]+k.vtab+0xC);
  if(!mk)throw Stop{"This isn't a stage module. Only stage modules (st_....rel) can run in the viewer."};
  c.limit=c.steps+200000000;st=c.call(mk,{0});if(!st)throw Stop{"The stage object couldn't be made."};
  u32 ar=c.alloc(0x100);c.wr(st+0x1A0,ar);u32 v=c.rd(st+0x3C);c.limit=c.steps+400000000;c.call(c.rd(v+0x64),{st}); }
inline void Game::tick(){
  frame++;sceneF++;c.limit=c.steps+60000000; for(u32 s=0x10;s<=0x38;s+=4){auto l=tasks;for(u32 t:l){u32 v=c.rd(t+0x3C);if(!c.ok(v))continue;u32 f=c.rd(v+s);if(f>=c.codeLo&&f<c.codeHi)c.call(f,{t});}}
  poseAll();
  for(auto&p:play)each(p.first,[&](Track1&t,int){t.frame+=t.rate;if(t.frame>=t.n)t.frame=t.loop?fmodf(t.frame,(float)t.n):(float)t.n;else if(t.frame<0)t.frame=t.loop?t.frame+t.n:0;}); }
// who owns a scene model: the object whose model list holds it
inline void Game::poseAll(){ std::map<u32,u32> own;for(u32 t:tasks){u32 l=c.rd(t+0x44),n=c.rd(t+0x58);if(t!=st&&c.ok(l)&&n<64)for(u32 i=0;i<n;i++)own[c.rd(l+4*i)]=t;}for(auto&i:inst)if(i.alive){auto o=own.find(i.scn);if(o!=own.end())i.owner=o->second;i.visible=!hidden.count(i.owner);if(i.posed!=frame+1)poseOne(i);} }
inline void Game::poseOne(Inst&i){ if(!i.model)return;auto&M=*i.model->model; const brawl::Chr*C=nullptr;const brawl::Vis*V=nullptr;float f=0,fv=0;i.clr=i.srt=nullptr;
  each(i.anim,[&](Track1&t,int){auto r=anmAt.find(t.res);if(!t.bound||r==anmAt.end()||!r->second.item)return;switch(r->second.kind){case 0:C=chr(r->second.item);f=t.frame;break;case 1:V=vis(r->second.item);fv=t.frame;break;case 2:i.clr=r->second.item;i.clrF=t.frame;break;case 4:i.srt=r->second.item;i.srtF=t.frame;break;}});
  u32 ob=c.rd(i.scn+0xD4),of=c.ok(ob)?c.rd(c.rd(ob)+0xC):0;brawl::Mtx B;if(of>=c.codeLo&&of<c.codeHi){memcpy(i.mtx,B.m,48);u64 l=c.limit;c.limit=c.steps+1000000;c.call(of,{ob,2,i.scn,0,0});c.limit=l;} memcpy(B.m,i.mtx,48);u32 cb=c.rd(i.scn+0x11C),node=c.rh(i.scn+0x122),fo=cbLocal+0x60;u32 f1=c.ok(cb)?c.rd(c.rd(cb)+0xC):0;
  brawl::pose(M,C,f,B,i.W,[&](int b,brawl::Srt&q){ if(!f1||(u32)b!=node)return; for(int k=0;k<3;k++){c.wf(cbLocal+4*k,q.s[k]);c.wf(cbLocal+12+4*k,q.r[k]);c.wf(cbLocal+24+4*k,q.t[k]);}c.wr(cbLocal+84,0);c.wh(fo+6,0xFFFF);u64 l=c.limit;c.limit=c.steps+1000000;c.call(f1,{cb,cbLocal,i.res,fo});c.limit=l;for(int k=0;k<3;k++){q.s[k]=c.rf(cbLocal+4*k);q.r[k]=c.rf(cbLocal+12+4*k);q.t[k]=c.rf(cbLocal+24+4*k);}if(c.rd(cbLocal+84)){q.full=true;for(int k=0;k<12;k++)q.m.m[k]=c.rf(cbLocal+36+4*k);}node=c.rh(fo+6); });
  i.shown.assign(M.bone.size(),1);u32 d=c.rd(i.res+0x14);if(d){d+=i.res;for(size_t b=0;b<M.bone.size();b++){u32 p=c.rd(d+8+16*((u32)b+1)+12);i.shown[b]=p?c.rd(d+p+0x14)>>8&1:1;}}if(V)for(size_t b=0;b<M.bone.size();b++){auto q=V->e.find(M.bone[b].name);if(q!=V->e.end())i.shown[b]=V->at(q->second,fv);} }
}
