#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mv {
constexpr double maxSeconds = 120.0;
constexpr int maxZones = 256;
constexpr double pi = 3.14159265358979323846;
enum class Fx { reverb, delay, reverse, stutter, doubler, phone, pitch };
struct Spec { const char* name; const char* aName; const char* bName; const char* aUnit; const char* bUnit; float aMin,aMax,aDefault,bMin,bMax,bDefault,mix; };
inline constexpr std::array<Spec,7> specs {{
 {"REVERB","Decay","Damping"," s"," %",0.15f,4,1.8f,0,100,45,.45f},
 {"DELAY","Time","Feedback"," ms"," %",50,1000,375,0,85,38,.50f},
 {"REVERSE","Rise","Darkness"," ms"," %",100,1800,800,0,100,35,.75f},
 {"STUTTER","Slice","Gate"," ms"," %",25,500,125,10,100,85,1.f},
 {"DOUBLER","Spread","Detune"," ms"," ct",5,45,19,0,30,12,.55f},
 {"PHONE","Low cut","High cut"," Hz"," Hz",150,1200,350,1600,5000,3000,1.f},
 {"PITCH","Shift","Grain"," st"," ms",-12,12,-5,25,100,45,1.f}
}};
struct Zone { int begin=0,end=0; Fx fx=Fx::reverb; float mix=.45f,a=1.8f,b=45.f; };
struct Audio {
 double rate=48000;
 std::vector<std::vector<float>> ch;
 int size() const { return ch.empty()?0:static_cast<int>(ch.front().size()); }
 int channels() const { return static_cast<int>(ch.size()); }
};
struct Phrase { int begin,end; };
inline Zone makeZone(Fx f,int begin,int end) {
 const auto& s=specs[static_cast<int>(f)]; return {begin,end,f,s.mix,s.aDefault,s.bDefault};
}
inline bool valid(const Audio& a) {
 if (!(a.rate>=8000 && a.rate<=192000) || a.channels()<1 || a.channels()>2 || a.size()<1 || a.size()>a.rate*maxSeconds) return false;
 for(const auto& c:a.ch) if(static_cast<int>(c.size())!=a.size()) return false;
 return true;
}
inline Zone sanitize(Zone z, int n) {
 int kind=std::clamp(static_cast<int>(z.fx),0,6); z.fx=static_cast<Fx>(kind);
 auto s=specs[kind];
 z.begin=std::clamp(z.begin,0,n); z.end=std::clamp(z.end,z.begin,n);
 auto finiteClamp=[](float v,float lo,float hi,float d){return std::isfinite(v)?std::clamp(v,lo,hi):d;};
 z.mix=finiteClamp(z.mix,0,1,s.mix); z.a=finiteClamp(z.a,s.aMin,s.aMax,s.aDefault); z.b=finiteClamp(z.b,s.bMin,s.bMax,s.bDefault); return z;
}
inline float interp(const std::vector<float>& x,double t) {
 if(t<0 || t>=double(x.size())) return 0.f;
 int i=int(t); float f=float(t-i); return x[i]*(1-f)+(i+1<int(x.size())?x[i+1]:0.f)*f;
}
inline float edge(int i,int n,int fade) {
 if(fade<=0)return 1.f;
 return std::clamp(float(std::min(i,n-1-i))/float(fade),0.f,1.f);
}
inline std::vector<Phrase> analyse(const Audio& a) {
 std::vector<Phrase> result; if(!valid(a))return result;
 int n=a.size(), step=std::max(1,int(a.rate*.01)), gap=int(a.rate*.11);
 float peak=0; for(auto& c:a.ch)for(float v:c)peak=std::max(peak,std::abs(v));
 float threshold=std::max(.003f,peak*.055f); int begin=-1,last=-1;
 for(int i=0;i<n;i+=step){float p=0; for(auto& c:a.ch)for(int j=i;j<std::min(n,i+step);++j)p=std::max(p,std::abs(c[j]));
 if(p>=threshold){if(begin<0)begin=i;last=std::min(n,i+step);}
 else if(begin>=0 && i-last>gap){result.push_back({std::max(0,begin-step),std::min(n,last+step)});begin=-1;}
 } if(begin>=0)result.push_back({std::max(0,begin-step),std::min(n,last+step)});return result;
}
// Offline dual-overlap pitch shifter: fixed timeline, independently resampled grains.
inline std::vector<float> pitch(const std::vector<float>& in,double ratio,int grain) {
 int n=int(in.size()); grain=std::max(32,grain); int hop=grain/2;
 std::vector<float> out(n,0),weights(n,0);
 for(int centre=0;centre<n+hop;centre+=hop) {
   for(int j=0;j<grain;++j){int k=centre+j-grain/2;if(k<0||k>=n)continue;
     float w=float(.5-.5*std::cos(2*pi*j/(grain-1)));
     double p=centre+(j-grain/2)*ratio;
     out[k]+=interp(in,p)*w;weights[k]+=w;}
 }
 for(int i=0;i<n;++i)if(weights[i]>1e-5f)out[i]/=weights[i];
 return out;
}
// Four decorrelated feedback combs, with damped feedback and short allpass diffusion.
inline std::vector<float> room(const std::vector<float>& x,int length,double sr,float decay,float damp,int channel) {
 std::vector<float> y(length,0.f); constexpr double delays[]={.0297,.0371,.0411,.0437};
 for(double d:delays){int len=std::max(1,int(sr*(d+channel*.0013)));std::vector<float> line(len,0.f);
 float feedback=std::pow(.001f,float(len/(sr*decay)));float low=0;
 for(int i=0;i<length;++i){int k=i%len;float v=line[k];low+=(v-low)*(1.f-.8f*damp);line[k]=(i<int(x.size())?x[i]:0.f)+feedback*low;y[i]+=v*.22f;}
 }
 for(double d:{.005,.0017}){int len=std::max(1,int(sr*d));std::vector<float> l(len,0.f);for(int i=0;i<length;++i){int k=i%len;float z=l[k],v=y[i];y[i]=z-.55f*v;l[k]=v+.55f*y[i];}}
 return y;
}
inline Audio render(const Audio& src,const std::vector<Zone>& zones) {
 if(!valid(src))return {};
 Audio out=src; int original=src.size(); double sr=src.rate;
 if(zones.empty())return out;
 // Stereo doubling is available even when importing a mono vocal.
 if(out.channels()==1 && std::any_of(zones.begin(),zones.end(),[](auto z){return z.fx==Fx::doubler&&z.mix>0;}))out.ch.push_back(out.ch[0]);
 int n=original;
 for(auto raw:zones){auto z=sanitize(raw,original);if(z.end<=z.begin || z.mix<=0)continue;
 if(z.fx==Fx::reverb)n=std::max(n,z.end+int(z.a*sr));
 if(z.fx==Fx::delay){int repeats=z.b>0?std::clamp(int(std::ceil(std::log(.005)/std::log(std::max(.01f,z.b/100.f)))),1,12):1;n=std::max(n,z.end+int(z.a*.001*sr)*repeats);}
 }
 n=std::min(n,original+int(sr*12));for(auto& c:out.ch)c.resize(n,0.f);
 for(auto raw:zones){auto z=sanitize(raw,original);int len=z.end-z.begin;if(len<2||z.mix<=0)continue;
 int fade=std::min(len/2,std::max(1,int(sr*.008)));int a=int(z.a*sr*.001f);
 for(int c=0;c<out.channels();++c){
 auto& dst=out.ch[c];std::vector<float> x(dst.begin()+z.begin,dst.begin()+z.end),wet(len,0.f);
 if(z.fx==Fx::reverb){int tail=int(sr*z.a);wet=room(x,std::min(len+tail,n-z.begin),sr,z.a,z.b*.01f,c);}
 else if(z.fx==Fx::delay){int step=std::max(1,a);int repeats=z.b>0?std::clamp(int(std::ceil(std::log(.005)/std::log(std::max(.01f,z.b/100.f)))),1,12):1;wet.resize(std::min(n-z.begin,len+repeats*step),0.f);
 float gain=.85f;for(int rep=1;rep<=repeats;++rep){int off=rep*step;for(int i=0;i<len && i+off<int(wet.size());++i)wet[i+off]+=x[i]*gain*edge(i,len,fade);gain*=z.b*.01f;}
 }
 else if(z.fx==Fx::reverse){int lead=std::min(z.begin,std::max(1,a));if(lead>0){
 int seedLen=std::min(len,std::max(1,int(sr*.2)));std::vector<float> seed(x.begin(),x.begin()+seedLen);std::reverse(seed.begin(),seed.end());
 auto rev=room(seed,lead+seedLen,sr,std::max(.15f,z.a*.001f),z.b*.01f,c);
 for(int i=0;i<lead;++i){float ramp=float(i)/std::max(1,lead-1);dst[z.begin-lead+i]+=rev[lead+seedLen-1-i]*z.mix*ramp;}
 }continue;}
 else if(z.fx==Fx::stutter){int slice=std::clamp(a,1,len),on=std::max(1,int(slice*z.b*.01f)),ramp=std::min(on/2,std::max(1,int(sr*.003)));
 for(int i=0;i<len;++i){int j=i%slice;if(j<on)wet[i]=x[j]*edge(j,on,ramp);}}
 else if(z.fx==Fx::doubler){double ratio=std::pow(2.,(c==0?-1.:1.)*z.b/1200.);auto shifted=pitch(x,ratio,int(sr*.055));
 int d=std::max(1,int(a*(c==0?.66:1.35)));for(int i=0;i<len;++i)wet[i]=.62f*x[i]+.65f*interp(shifted,i-d);}
 else if(z.fx==Fx::phone){double hp=std::exp(-2*pi*z.a/sr),lp=std::exp(-2*pi*z.b/sr);float prev=0,h=0,l=0;
 for(int i=0;i<len;++i){h=float(hp*(h+x[i]-prev));prev=x[i];l=float((1-lp)*h+lp*l);wet[i]=std::tanh(2.2f*l)*.65f;}}
 else if(z.fx==Fx::pitch){wet=std::abs(z.a)<.001f?x:pitch(x,std::pow(2.,z.a/12.),int(sr*z.b*.001));}
 for(int i=0;i<int(wet.size()) && z.begin+i<n;++i){float envelope=i<len?edge(i,len,fade):1.f;float m=z.mix*envelope;
 if(z.fx==Fx::reverb||z.fx==Fx::delay)dst[z.begin+i]+=wet[i]*z.mix*(i<len?std::min(1.f,float(i)/fade):1.f);
 else dst[z.begin+i]=dst[z.begin+i]*(1-m)+wet[i]*m;}
 }
 }
 // Keep headroom on overlapping sends; leave untouched files bit-identical.
 float peak=0;for(auto& c:out.ch)for(auto& v:c){if(!std::isfinite(v))v=0;peak=std::max(peak,std::abs(v));}
 if(peak>.999f)for(auto& c:out.ch)for(auto& v:c)v*=.999f/peak;
 return out;
}
}
