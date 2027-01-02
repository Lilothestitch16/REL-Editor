// Reads stage lighting (SCN0): light sets, ambient colours, lights and fog, all of which can change over time.
#pragma once
#include "anim.hpp"
namespace brawl {
struct ColorT{std::vector<u32> v;void at(float f,float*o)const{u32 c=v.empty()?0:v[std::min(v.size()-1,(size_t)std::max(0.f,f))];for(int i=0;i<4;i++)o[i]=(c>>(24-8*i)&255)/255.f;}};
struct Light{Str name;int type=1;bool on=true,spec=false;Track pos[3],aim[3],cut,dist,bright,shine;ColorT col,scol;int distFn=0,spotFn=0;};
struct Fog{Str name;int type=0;Track a,b;ColorT col;}; struct LightSet{Str name,amb;std::vector<Str> lights;};
struct Scene{Str name;int frames=1;bool loop=false;std::map<int,LightSet> sets;std::map<Str,ColorT> amb;std::map<Str,Light> light;std::map<int,Fog> fog;};
inline std::shared_ptr<Scene> readScene(const Rd&r,size_t o,const Str&name){
  auto S=std::make_shared<Scene>();S->name=name;if(!r.tag(o,"SCN0"))throw Bad("This isn't lighting data (SCN0).");int ver=r.i(o+8);if(ver!=4&&ver!=5)throw Bad("This lighting version isn't supported.");size_t x=ver==5?4:0;S->frames=std::max<int>(1,r.h(o+0x30+x));S->loop=r.w(o+0x34+x)==1; size_t d=o+r.w(o+0x10);
  auto key=[&](size_t at,bool fix){Track t;t.on=true;if(fix){t.c=r.f(at);return t;}size_t z=at+r.i(at);int n=r.h(z);z+=4;for(int i=0;i<n;i++,z+=12)t.k.push_back({r.f(z+4),r.f(z+8),r.f(z)});return t;};
  auto col=[&](size_t at,bool fix){ColorT c;if(fix)c.v.push_back(r.w(at));else{size_t z=at+r.i(at);for(int i=0;i<=S->frames;i++){if(z+4*i+4>r.n)break;c.v.push_back(r.w(z+4*i));}}return c;};
  for(auto&g:dict(r,d))for(auto&e:dict(r,g.second)){ size_t p=e.second;int id=r.i(p+0x10);
    if(g.first=="LightSet(NW4R)"){LightSet s;s.name=e.first;if(int a=r.i(p+0x14))s.amb=r.s(p+a);int n=r.b(p+0x1A);for(int i=0;i<n&&i<8;i++){int a=r.i(p+0x1C+4*i);if(a)s.lights.push_back(r.s(p+0x1C+a));}S->sets[id]=s;}
    else if(g.first=="AmbLights(NW4R)")S->amb[e.first]=col(p+0x18,r.b(p+0x14)&0x80);
    else if(g.first=="Lights(NW4R)"){Light l;l.name=e.first;u32 f=r.h(p+0x1C),u=r.h(p+0x1E);l.type=u&3;l.on=u&4;l.spec=u&8;for(int i=0;i<3;i++){l.pos[i]=key(p+0x24+4*i,f>>(3+i)&1);l.aim[i]=key(p+0x34+4*i,f>>(8+i)&1);}l.col=col(p+0x30,f>>6&1);l.distFn=r.i(p+0x40);l.dist=key(p+0x44,f>>12&1);l.bright=key(p+0x48,f>>13&1);l.spotFn=r.i(p+0x4C);l.cut=key(p+0x50,f>>11&1);l.scol=col(p+0x54,f>>14&1);l.shine=key(p+0x58,f>>15&1);S->light[e.first]=l;}
    else if(g.first=="Fogs(NW4R)"){Fog q;q.name=e.first;u32 f=r.b(p+0x14);q.type=r.i(p+0x18);q.a=key(p+0x1C,f>>5&1);q.b=key(p+0x20,f>>6&1);q.col=col(p+0x24,f>>7&1);S->fog[id]=q;} }
  return S; }
}
