#include "../Source/Engine.h"
#include <cassert>
#include <iostream>
int main(){
 mv::Audio x; x.rate=48000; x.ch.resize(1); x.ch[0].resize(48000);
 for(int i=4800;i<24000;++i)x.ch[0][i]=.2f*std::sin(2*mv::pi*220*i/x.rate);
 assert(mv::valid(x));assert(mv::render(x,{}).ch==x.ch);
 auto p=mv::analyse(x);assert(p.size()==1);assert(p[0].begin<4800&&p[0].end>=24000);
 for(int f=0;f<7;++f){auto z=mv::makeZone(static_cast<mv::Fx>(f),4800,24000);auto y=mv::render(x,{z});
 assert(y.size()>=x.size());double delta=0;for(int i=0;i<x.size();++i)delta+=std::abs(y.ch[0][i]-x.ch[0][i]);
 assert(delta>0.01);for(auto& c:y.ch)for(auto v:c)assert(std::isfinite(v)&&std::abs(v)<=1.f);
 if(f==int(mv::Fx::reverse)){double before=0;for(int i=0;i<4800;++i)before+=std::abs(y.ch[0][i]);assert(before>.01);}
 if(f==int(mv::Fx::doubler))assert(y.channels()==2);
 std::cout<<mv::specs[f].name<<" OK ("<<delta<<")\n";
 }
 auto full=mv::render(x,{mv::makeZone(mv::Fx::delay,0,x.size()),mv::makeZone(mv::Fx::reverb,10000,30000)});assert(full.size()>x.size());
 std::cout<<"DSP checks passed\n";
}
