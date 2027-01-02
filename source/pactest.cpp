// Command-line check: lists what is in .pac/.pcs files, and with -f throws damaged copies at the reader.
#include "brawl.hpp"
#include <fstream>
#include <iterator>
#include <random>
using namespace brawl;
int main(int c,char**v){ bool fz=c>1&&!strcmp(v[1],"-f"); for(int i=1+fz;i<c;i++){std::ifstream f(v[i],std::ios::binary);Buf b((std::istreambuf_iterator<char>(f)),{});
  if(fz){std::mt19937 g(1);int ok=0,bad=0;Buf raw=b;if(isLz(b.data(),b.size()))raw=unlz(b.data(),b.size());int N=60;for(int k=0;k<N;k++){Buf d=k%3?raw:b;if(k%5==4)d.resize(g()%d.size());int n=1+g()%400;for(int j=0;j<n&&d.size();j++)d[k%2?g()%d.size():g()%std::min<size_t>(d.size(),0x40000)]=(u8)g();File q;try{q.open(d,"x");ok++;}catch(Bad&){bad++;}}printf("%s: %d opened, %d refused, no crash\n",v[i],ok,bad);continue;}
  File q;try{q.open(b,v[i]);}catch(Bad&e){printf("%s: %s\n",v[i],e.what());continue;} int nm=0,no=0,nt=0,miss=0,ob=0;size_t tr=0;
  File::each(q.root.get(),[&](Node*n){if(n->model){nm++;no+=n->model->obj.size();tr+=n->model->tris;if(n->model->problem.size())printf("  MODEL %s: %s\n",n->name.c_str(),n->model->problem.c_str());for(auto&x:n->model->obj){if(x.problem.size()){ob++;printf("  OBJ %s/%s: %s\n",n->name.c_str(),x.name.c_str(),x.problem.c_str());}if(!x.drawn)printf("  not drawn %s/%s\n",n->name.c_str(),x.name.c_str());}for(auto&m:n->model->mat){if(m.problem.size())printf("  MAT %s/%s: %s\n",n->name.c_str(),m.name.c_str(),m.problem.c_str());for(auto&t:m.refs)if(!q.tex(t.tex,n)){miss++;printf("  no texture %s for %s/%s\n",t.tex.c_str(),n->name.c_str(),m.name.c_str());}}}if(n->tex){nt++;if(n->tex->problem.size())printf("  TEX %s: %s\n",n->name.c_str(),n->tex->problem.c_str());}});
  printf("%s: %d models, %d objects, %zu triangles, %d textures; %d bad objects, %d missing textures%s\n",v[i],nm,no,tr,nt,ob,miss,q.warn.c_str()); } }
