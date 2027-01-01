#include "Processor.h"
#include "Editor.h"
MVProcessor::MVProcessor():AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)){}
bool MVProcessor::isBusesLayoutSupported(const BusesLayout& x)const{
 auto in=x.getMainInputChannelSet(),out=x.getMainOutputChannelSet();
 return (out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo())&&in==out;
}
void MVProcessor::prepareToPlay(double sr,int){
 const juce::SpinLock::ScopedLockType lock(ioLock);
 recording=false;playing=false;preview.reset();previewPosition=0;playSeconds=0;captureCount=0;currentRate=sr;
 capture.rate=sr;capture.ch.clear();if(sr>=8000&&sr<=192000)capture.ch.resize(size_t(getTotalNumInputChannels()),std::vector<float>(size_t(sr*mv::maxSeconds)));
}
void MVProcessor::releaseResources(){const juce::SpinLock::ScopedLockType lock(ioLock);recording=false;playing=false;preview.reset();capture.ch.clear();captureCount=0;currentRate=0;}
void MVProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&){
 juce::ScopedNoDenormals no;
 for(int ch=getTotalNumInputChannels();ch<b.getNumChannels();++ch)b.clear(ch,0,b.getNumSamples());
 if(!recording.load()&&!playing.load())return;
 const juce::SpinLock::ScopedTryLockType lock(ioLock);if(!lock.isLocked())return;
 int n=b.getNumSamples();
 if(recording.load()&&!capture.ch.empty()){
 int pos=captureCount.load(),amount=juce::jmin(n,capture.size()-pos);
 if(amount>0){for(int c=0;c<capture.channels();++c)std::copy_n(b.getReadPointer(juce::jmin(c,b.getNumChannels()-1)),amount,capture.ch[c].begin()+pos);captureCount.store(pos+amount);}
 if(pos+amount>=capture.size())recording=false;
 }
 if(playing.load()&&preview&&preview->size()>0&&currentRate.load()>0){
 auto& audio=*preview;double step=audio.rate/currentRate.load();int out=b.getNumChannels();b.clear();
 for(int i=0;i<n;++i){if(previewPosition>=audio.size()){
 if(loopPreview.load())previewPosition=0;else{playing=false;break;}}
 for(int c=0;c<out;++c){float v=mv::interp(audio.ch[juce::jmin(c,audio.channels()-1)],previewPosition);
 if(out==1&&audio.channels()==2)v=.5f*(v+mv::interp(audio.ch[1],previewPosition));b.setSample(c,i,v);}
 previewPosition+=step;}
 playSeconds.store(previewPosition/audio.rate);
 }
}
MVProcessor::State MVProcessor::state()const{std::lock_guard<std::mutex> l(modelMutex);return project;}
void MVProcessor::setAudio(mv::Audio a){if(!mv::valid(a))return;stopAudition();std::lock_guard<std::mutex> l(modelMutex);project.audio=std::make_shared<const mv::Audio>(std::move(a));project.zones.clear();++project.revision;}
void MVProcessor::setZones(std::vector<mv::Zone> zs){std::lock_guard<std::mutex> l(modelMutex);if(!project.audio)return;if(zs.size()>mv::maxZones)zs.resize(mv::maxZones);for(auto& z:zs)z=mv::sanitize(z,project.audio->size());project.zones=std::move(zs);++project.revision;}
bool MVProcessor::startCapture(){const juce::SpinLock::ScopedLockType l(ioLock);if(capture.ch.empty())return false;playing=false;preview.reset();playSeconds=0;captureCount=0;recording=true;return true;}
void MVProcessor::stopCapture(){recording=false;}
mv::Audio MVProcessor::takeCapture(){const juce::SpinLock::ScopedLockType l(ioLock);recording=false;mv::Audio a;a.rate=capture.rate;int n=captureCount.exchange(0);if(n>0&&n<=capture.size()){for(auto& c:capture.ch)a.ch.emplace_back(c.begin(),c.begin()+n);}return a;}
void MVProcessor::audition(std::shared_ptr<const mv::Audio> a,bool loop){const juce::SpinLock::ScopedLockType l(ioLock);recording=false;preview=std::move(a);previewPosition=0;playSeconds=0;loopPreview=loop;playing=preview&&preview->size()>0;}
void MVProcessor::stopAudition(){const juce::SpinLock::ScopedLockType l(ioLock);playing=false;preview.reset();previewPosition=0;playSeconds=0;}
void MVProcessor::getStateInformation(juce::MemoryBlock& b){
 auto s=state();juce::MemoryOutputStream o(b,false);o.writeInt(0x4d564331);o.writeBool(bool(s.audio));
 if(!s.audio)return;
 o.writeDouble(s.audio->rate);o.writeInt(s.audio->channels());o.writeInt(s.audio->size());
 for(auto& c:s.audio->ch)o.write(c.data(),c.size()*sizeof(float));
 o.writeInt(int(s.zones.size()));for(auto& z:s.zones){o.writeInt(z.begin);o.writeInt(z.end);o.writeInt(int(z.fx));o.writeFloat(z.mix);o.writeFloat(z.a);o.writeFloat(z.b);}
}
void MVProcessor::setStateInformation(const void* data,int bytes){
 if(bytes<5)return;juce::MemoryInputStream in(data,size_t(bytes),false);if(in.readInt()!=0x4d564331)return;
 stopCapture();stopAudition();
 if(!in.readBool()){std::lock_guard<std::mutex> l(modelMutex);project.audio.reset();project.zones.clear();++project.revision;return;}
 mv::Audio a;a.rate=in.readDouble();int c=in.readInt(),n=in.readInt();
 if(!(a.rate>=8000&&a.rate<=192000)||c<1||c>2||n<1||n>a.rate*mv::maxSeconds||int64_t(n)*c*4+4>in.getNumBytesRemaining())return;
 a.ch.resize(c);for(auto& x:a.ch){x.resize(n);if(in.read(x.data(),n*4)!=n*4)return;for(auto& v:x)if(!std::isfinite(v))v=0;}
 int count=in.readInt();if(count<0||count>mv::maxZones||int64_t(count)*24>in.getNumBytesRemaining())return;
 std::vector<mv::Zone> zones;for(int i=0;i<count;++i){mv::Zone z;z.begin=in.readInt();z.end=in.readInt();z.fx=static_cast<mv::Fx>(in.readInt());z.mix=in.readFloat();z.a=in.readFloat();z.b=in.readFloat();zones.push_back(mv::sanitize(z,n));}
 std::lock_guard<std::mutex> l(modelMutex);project.audio=std::make_shared<const mv::Audio>(std::move(a));project.zones=std::move(zones);++project.revision;
}
juce::AudioProcessorEditor* MVProcessor::createEditor(){return new MVEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new MVProcessor();}
