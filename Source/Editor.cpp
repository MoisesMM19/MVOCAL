#include "Editor.h"
#include <chrono>
namespace {
using namespace juce;
const Colour bg(0xff10151e), panel(0xff181f2b), inset(0xff0c121b), line(0xff303c4d), white(0xffe6edf7), muted(0xff91a2b8), mint(0xff72e7c2);
const std::array<Colour,7> colours{{Colour(0xffaeb2ff),Colour(0xfff9be70),Colour(0xff79d3f0),Colour(0xffffd66b),Colour(0xff65e3b4),Colour(0xfffc8b93),Colour(0xffe39cf0)}};
const std::array<const char*,7> descriptions{{"Espacio y colas de ambiente.","Ecos de la zona seleccionada.","Ambiente invertido antes de la palabra.","Repite el inicio de la zona al ritmo del slice.","Dos voces con microretardo y desafinación.","Voz filtrada, estilo llamada telefónica.","Cambio de tono granular sin variar la duración."}};
Font font(float size,bool bold=false){return Font(size,bold?Font::bold:Font::plain);}
String timeText(double sec){return String(sec,2)+" s";}
Colour colorFor(mv::Fx f){return colours[size_t(std::clamp(int(f),0,6))];}
}
class MVEditor::Style final:public juce::LookAndFeel_V4{
public:
 Style(){setColour(juce::TextButton::buttonColourId,panel);setColour(juce::TextButton::buttonOnColourId,mint);setColour(juce::TextButton::textColourOffId,white);setColour(juce::TextButton::textColourOnId,bg);setColour(juce::Slider::textBoxTextColourId,white);setColour(juce::Slider::textBoxBackgroundColourId,inset);setColour(juce::Slider::textBoxOutlineColourId,line);setColour(juce::Slider::thumbColourId,mint);setColour(juce::Slider::trackColourId,mint);setColour(juce::Slider::backgroundColourId,line);}
 void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour& c,bool over,bool down)override{
 auto r=b.getLocalBounds().toFloat().reduced(.7f);g.setColour(c.withMultipliedBrightness(down?.8f:over?1.18f:1.f).withMultipliedAlpha(b.isEnabled()?1.f:.35f));g.fillRoundedRectangle(r,7);g.setColour(line.withAlpha(.8f));g.drawRoundedRectangle(r,7,1);
 }
 juce::Font getTextButtonFont(juce::TextButton&,int h)override{return font(float(juce::jlimit(10,13,h-8)),true);}
 void drawRotarySlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float start,float end,juce::Slider&)override{
 float radius=juce::jmin(float(w),float(h))*.38f;auto centre=juce::Point<float>(x+w*.5f,y+h*.5f);auto rect=juce::Rectangle<float>(radius*2,radius*2).withCentre(centre);float angle=start+pos*(end-start);
 juce::Path arc;arc.addCentredArc(centre.x,centre.y,radius+5,radius+5,0,start,end,true);g.setColour(line);g.strokePath(arc,juce::PathStrokeType(4,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
 juce::Path filled;filled.addCentredArc(centre.x,centre.y,radius+5,radius+5,0,start,angle,true);g.setColour(mint);g.strokePath(filled,juce::PathStrokeType(4,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
 g.setColour(inset);g.fillEllipse(rect);g.setColour(line);g.drawEllipse(rect,1);g.setColour(mint);g.drawLine(centre.x+std::sin(angle)*radius*.48f,centre.y-std::cos(angle)*radius*.48f,centre.x+std::sin(angle)*radius*.82f,centre.y-std::cos(angle)*radius*.82f,3);
 }
};
MVEditor::MVEditor(MVProcessor& p):AudioProcessorEditor(&p),processor(p),style(std::make_unique<Style>()),wave(*this){
 setLookAndFeel(style.get());setResizable(true,true);setResizeLimits(940,610,1800,1100);setSize(1120,700);setWantsKeyboardFocus(true);
 formats.registerBasicFormats();
 // WaveView owns rendering and mouse gestures. It must be attached to the editor,
 // not just sized in resized(), or it never receives paint or input events.
 wave.setComponentID("mvocal.waveform");wave.setName("Vocal waveform");
 addAndMakeVisible(wave);
 auto setup=[this](juce::TextButton& b,std::function<void()> fn){addAndMakeVisible(b);b.onClick=std::move(fn);};
 setup(open,[this]{
 chooser=std::make_unique<juce::FileChooser>("Importar una voz",juce::File{},"*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a");
 chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<MVEditor>(this)](const juce::FileChooser& f){if(safe&&f.getResult().existsAsFile())safe->load(f.getResult());});
 });
 setup(capture,[this]{captureToggle();});setup(play,[this]{if(processor.isAuditioning()){processor.stopAudition();updateButtons();}else if(dryPreview&&model.audio){processor.audition(model.audio,loop.getToggleState());setStatus("Preview dry. Mantén activo el motor de audio de FL Studio.");}else requestRender(Action::preview);});
 setup(stop,[this]{processor.stopAudition();updateButtons();});setup(loop,[this]{processor.toggleLoop(loop.getToggleState());});
 setup(snap,[this]{snapEnabled=snap.getToggleState();wave.repaint();});setup(erase,[this]{eraseEnabled=erase.getToggleState();});
 setup(undo,[this]{stepHistory(true);});setup(redo,[this]{stepHistory(false);});setup(clear,[this]{if(!model.zones.empty()){selected=-1;changeZones({});}});
 setup(render,[this]{requestRender(Action::render);});setup(save,[this]{requestRender(Action::save);});
 setup(dry,[this]{dryPreview=dry.getToggleState();dry.setButtonText(dryPreview?"A/B DRY":"A/B WET");processor.stopAudition();});
 addAndMakeVisible(drag);drag.dragAction=[this]{performDrag();};drag.onClick=[this]{setStatus("Mantén pulsado DRAG TO FL y arrastra el WAV a la Playlist.");};
 for(auto* b:{&loop,&snap,&erase,&dry})b->setClickingTogglesState(true);snap.setToggleState(true,juce::dontSendNotification);
 for(size_t i=0;i<fxButtons.size();++i){auto& b=fxButtons[i];b.setButtonText(mv::specs[i].name);setup(b,[this,i]{brush=static_cast<mv::Fx>(i);selected=-1;eraseEnabled=false;erase.setToggleState(false,juce::dontSendNotification);updateInspector();updateButtons();wave.repaint();});}
 for(size_t i=0;i<sliders.size();++i){auto& s=sliders[i];s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(juce::Slider::TextBoxBelow,false,78,22);addAndMakeVisible(s);s.onValueChange=[this]{parameterChanged();};s.onDragStart=[this]{if(selected>=0){past.push_back(model.zones);if(past.size()>64)past.erase(past.begin());future.clear();}};
 auto& l=sliderLabels[i];l.setJustificationType(juce::Justification::centred);l.setFont(font(12,true));l.setColour(juce::Label::textColourId,muted);addAndMakeVisible(l);}
 for(auto* s:{&zoom,&scroll}){s->setSliderStyle(juce::Slider::LinearHorizontal);s->setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);addAndMakeVisible(*s);}
 zoom.setRange(1,12,.1);zoom.setValue(1);zoom.onValueChange=[this]{wave.zoom=float(zoom.getValue());wave.repaint();};
 scroll.setRange(0,1,.001);scroll.setValue(0);scroll.onValueChange=[this]{wave.offset=float(scroll.getValue());wave.repaint();};
 for(auto* l:{&status,&detail,&clipName}){l->setFont(font(13));l->setColour(juce::Label::textColourId,muted);addAndMakeVisible(*l);}
 detail.setFont(font(13));clipName.setFont(font(12,true));setStatus("Importa un archivo o captura la voz del Mixer.");
 resized();refresh(true);startTimerHz(20);
}
MVEditor::~MVEditor(){stopTimer();if(captureActive){processor.stopCapture();auto a=processor.takeCapture();if(mv::valid(a))processor.setAudio(std::move(a));}processor.stopAudition();setLookAndFeel(nullptr);}
void MVEditor::paint(juce::Graphics& g){
 g.fillAll(bg);auto w=getWidth(),h=getHeight();
 g.setColour(mint);g.fillRoundedRectangle(20,19,30,30,8);g.setColour(bg);g.setFont(font(20,true));g.drawText("M",20,19,30,30,juce::Justification::centred);
 g.setColour(white);g.setFont(font(28,true));g.drawText("MVOCAL",60,12,180,40,juce::Justification::centredLeft);
 g.setColour(muted);g.setFont(font(12));g.drawText("VOCAL EFFECT PAINTER",62,47,190,20,juce::Justification::centredLeft);
 g.setColour(line);g.drawHorizontalLine(77,20,float(w-20));
 g.setColour(panel);g.fillRoundedRectangle(20,95,162,float(h-143),12);g.fillRoundedRectangle(195,float(h-221),float(w-215),173,12);
 g.setFont(font(11,true));g.setColour(muted);g.drawText("EFFECT BRUSH",32,106,140,21,juce::Justification::centredLeft);
 g.setColour(mint);g.setFont(font(11,true));g.drawText("WAVEFORM / ZONES",207,86,200,30,juce::Justification::centredLeft);
 g.setColour(muted);g.setFont(font(11));g.drawText("ZOOM",207,h-251,55,22,juce::Justification::centredLeft);g.drawText("SCROLL",w/2+15,h-251,60,22,juce::Justification::centredLeft);
 const auto f=selected>=0&&selected<int(model.zones.size())?model.zones[size_t(selected)].fx:brush;
 g.setColour(colorFor(f));g.setFont(font(22,true));g.drawText(mv::specs[int(f)].name,217,h-211,230,33,juce::Justification::centredLeft);
 g.setColour(muted);g.setFont(font(12));g.drawFittedText(descriptions[int(f)],217,h-171,juce::jmax(135,w/4-35),55,juce::Justification::topLeft,3);
 if(selected>=0&&selected<int(model.zones.size())&&model.audio){auto z=model.zones[size_t(selected)];g.setColour(colorFor(f));g.setFont(font(12,true));g.drawText(timeText(z.begin/model.audio->rate)+" — "+timeText(z.end/model.audio->rate),217,h-103,220,25,juce::Justification::centredLeft);}
 g.setColour(line);g.drawHorizontalLine(h-40,20,float(w-20));g.setColour(muted);g.setFont(font(10,true));g.drawText("VST3  •  v0.1.1",w-150,h-35,130,26,juce::Justification::centredRight);
}
void MVEditor::resized(){
 int w=getWidth(),h=getHeight();int x=260;for(auto* b:{&open,&capture,&play,&stop,&loop,&dry}){int bw=b==&capture?92:b==&play?92:b==&dry?88:75;b->setBounds(x,24,bw,32);x+=bw+6;}
 clipName.setBounds(w-210,82,190,24);clipName.setJustificationType(juce::Justification::centredRight);
 int fy=139;for(auto& b:fxButtons){b.setBounds(31,fy,140,39);fy+=46;}erase.setBounds(31,fy+2,140,31);snap.setBounds(31,fy+39,140,31);
 int toolX=207;for(auto* b:{&undo,&redo,&clear}){b->setBounds(toolX,116,68,28);toolX+=74;}
 int xx=w-20;for(auto* b:{static_cast<juce::TextButton*>(&drag),&save,&render}){int bw=b==&drag?100:88;xx-=bw;b->setBounds(xx,116,bw,28);xx-=6;}
 wave.setBounds(195,153,w-215,h-423);
 zoom.setBounds(257,h-251,w/2-270,23);scroll.setBounds(w/2+75,h-251,w/2-95,23);
 int left=juce::jmax(435,w/3+125), available=w-left-34;
 for(int i=0;i<3;++i){int sw=available/3,px=left+i*sw;sliderLabels[size_t(i)].setBounds(px,h-208,sw,22);sliders[size_t(i)].setBounds(px+8,h-185,sw-16,122);}
 detail.setBounds(217,h-75,240,20);status.setBounds(20,h-35,w-180,26);
}
void MVEditor::setStatus(juce::String s){status.setText(s,juce::dontSendNotification);}
void MVEditor::refresh(bool force){
 auto next=processor.state();if(!force&&next.revision==model.revision)return;
 bool newAudio=next.audio!=model.audio;model=std::move(next);if(newAudio||force){wave.setSource(model.audio);selected=-1;past.clear();future.clear();}
 if(selected>=int(model.zones.size()))selected=-1;rendered.reset();dragFile=juce::File{};
 clipName.setText(model.audio?juce::String(model.audio->size()/model.audio->rate,2)+" s / "+juce::String(int(model.audio->rate))+" Hz":"NO AUDIO",juce::dontSendNotification);
 updateInspector();updateButtons();wave.repaint();repaint();
}
void MVEditor::updateButtons(){
 bool audio=bool(model.audio),busy=job.valid();play.setButtonText(processor.isAuditioning()?"STOP PREVIEW":"PREVIEW");capture.setButtonText(captureActive?"STOP REC":"CAPTURE");
 open.setEnabled(!captureActive);capture.setEnabled(!busy);play.setEnabled(audio&&!captureActive&&!busy);stop.setEnabled(processor.isAuditioning());render.setEnabled(audio&&!busy&&!captureActive);save.setEnabled(audio&&!busy&&!captureActive);drag.setEnabled(dragFile.existsAsFile()&&!busy&&!captureActive);
 undo.setEnabled(!past.empty());redo.setEnabled(!future.empty());clear.setEnabled(!model.zones.empty());
 for(size_t i=0;i<fxButtons.size();++i){auto& b=fxButtons[i];bool active=int(brush)==int(i);int count=0;for(auto z:model.zones)if(int(z.fx)==int(i))++count;b.setButtonText(juce::String(mv::specs[i].name)+(count?"   "+juce::String(count):""));b.setColour(juce::TextButton::buttonColourId,active?colours[i]:panel);b.setColour(juce::TextButton::textColourOffId,active?bg:colours[i]);}
}
void MVEditor::updateInspector(){
 updating=true;mv::Zone z=selected>=0&&selected<int(model.zones.size())?model.zones[size_t(selected)]:mv::makeZone(brush,0,0);auto s=mv::specs[int(z.fx)];
 sliders[0].setRange(0,100,1);sliders[0].setTextValueSuffix(" %");sliders[0].setValue(z.mix*100,juce::dontSendNotification);
 sliders[1].setRange(s.aMin,s.aMax,z.fx==mv::Fx::reverb?.05:1);sliders[1].setTextValueSuffix(s.aUnit);sliders[1].setValue(z.a,juce::dontSendNotification);
 sliders[2].setRange(s.bMin,s.bMax,1);sliders[2].setTextValueSuffix(s.bUnit);sliders[2].setValue(z.b,juce::dontSendNotification);
 sliderLabels[0].setText("MIX",juce::dontSendNotification);sliderLabels[1].setText(s.aName,juce::dontSendNotification);sliderLabels[2].setText(s.bName,juce::dontSendNotification);
 for(auto& sl:sliders)sl.setEnabled(selected>=0);
 detail.setText(selected>=0?"ZONA "+juce::String(selected+1)+"  /  ajusta sus parámetros":"Arrastra sobre la onda para crear una zona.",juce::dontSendNotification);
 updating=false;repaint();
}
void MVEditor::parameterChanged(){if(updating||selected<0||selected>=int(model.zones.size()))return;auto zs=model.zones;auto& z=zs[size_t(selected)];z.mix=float(sliders[0].getValue()/100);z.a=float(sliders[1].getValue());z.b=float(sliders[2].getValue());processor.setZones(std::move(zs));model=processor.state();rendered.reset();dragFile=juce::File{};processor.stopAudition();updateButtons();wave.repaint();}
void MVEditor::changeZones(std::vector<mv::Zone> z,bool history){if(history){past.push_back(model.zones);if(past.size()>64)past.erase(past.begin());future.clear();}processor.stopAudition();processor.setZones(std::move(z));refresh();}
void MVEditor::addZone(int a,int b){if(!model.audio||model.zones.size()>=mv::maxZones)return;int n=model.audio->size();a=juce::jlimit(0,n,a);b=juce::jlimit(0,n,b);if(b<a)std::swap(a,b);if(b-a<int(model.audio->rate*.015))return;auto z=model.zones;z.push_back(mv::makeZone(brush,a,b));selected=int(z.size())-1;changeZones(std::move(z));}
void MVEditor::selectZone(int i){selected=i;if(i>=0&&i<int(model.zones.size()))brush=model.zones[size_t(i)].fx;updateInspector();updateButtons();wave.repaint();}
void MVEditor::deleteZone(int i){if(i<0||i>=int(model.zones.size()))return;auto z=model.zones;z.erase(z.begin()+i);selected=-1;changeZones(std::move(z));}
void MVEditor::stepHistory(bool back){auto& from=back?past:future;auto& to=back?future:past;if(from.empty())return;to.push_back(model.zones);auto z=std::move(from.back());from.pop_back();selected=-1;changeZones(std::move(z),false);}
bool MVEditor::keyPressed(const juce::KeyPress& k){if(k==juce::KeyPress::deleteKey||k==juce::KeyPress::backspaceKey){deleteZone(selected);return true;}if(k.getModifiers().isCommandDown()&&(k.getKeyCode()=='Z'||k.getKeyCode()=='z')){stepHistory(!k.getModifiers().isShiftDown());return true;}return false;}
bool MVEditor::isInterestedInFileDrag(const juce::StringArray& files){return files.size()==1&&!captureActive;}
void MVEditor::filesDropped(const juce::StringArray& files,int,int){if(files.size()==1&&!captureActive)load(juce::File(files[0]));}
void MVEditor::load(const juce::File& file){
 std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));if(!reader){setStatus("Formato no compatible. Prueba WAV, AIFF o FLAC.");return;}
 if(reader->lengthInSamples<1||reader->sampleRate<8000||reader->sampleRate>192000||reader->lengthInSamples>reader->sampleRate*mv::maxSeconds){setStatus("Importa un clip de hasta 120 s, 8–192 kHz.");return;}
 int n=int(reader->lengthInSamples),c=juce::jlimit(1,2,int(reader->numChannels));juce::AudioBuffer<float> b(c,n);if(!reader->read(&b,0,n,0,true,true)){setStatus("No se pudo leer el audio.");return;}
 mv::Audio a;a.rate=reader->sampleRate;for(int i=0;i<c;++i)a.ch.emplace_back(b.getReadPointer(i),b.getReadPointer(i)+n);
 processor.setAudio(std::move(a));refresh();setStatus("Voz importada. Dibuja zonas o haz doble clic en una frase detectada.");
}
void MVEditor::captureToggle(){if(captureActive){processor.stopCapture();completeCapture();return;}if(!processor.startCapture()){setStatus("Activa el Mixer de FL Studio antes de capturar.");return;}captureActive=true;setStatus("Grabando la entrada del Mixer: reproduce las vocales.");updateButtons();}
void MVEditor::completeCapture(){captureActive=false;auto a=processor.takeCapture();if(mv::valid(a)){processor.setAudio(std::move(a));refresh();setStatus("Captura lista. Pinta efectos sobre la forma de onda.");}else setStatus("No se ha capturado audio. Reproduce el proyecto y vuelve a probar.");updateButtons();}
void MVEditor::requestRender(Action action){
 if(captureActive||!model.audio||job.valid())return;
 if(rendered&&renderedRevision==model.revision){completeAction(action);return;}
 pending=action;jobRevision=model.revision;auto source=model.audio;auto zones=model.zones;
 job=std::async(std::launch::async,[source,zones=std::move(zones)]{return mv::render(*source,zones);});setStatus("Procesando audio…");updateButtons();
}
void MVEditor::completeAction(Action a){
 if(!rendered)return;
 if(a==Action::preview){processor.audition(rendered,loop.getToggleState());setStatus("Preview wet. Mantén activo el motor de audio de FL Studio.");}
 if(a==Action::save)chooseSave();
 if(a==Action::render){
 auto dir=juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("MVOCAL Renders");dir.createDirectory();auto f=dir.getNonexistentChildFile("MVOCAL-render",".wav");
 if(writeWav(f)){dragFile=f;setStatus("WAV listo. Arrastra DRAG TO FL a la Playlist o pulsa SAVE WAV.");}else setStatus("No se pudo crear el WAV en Música/MVOCAL Renders.");
 }updateButtons();
}
bool MVEditor::writeWav(const juce::File& f){
 if(!rendered||rendered->size()<1)return false;
 auto a=rendered;auto stream=f.createOutputStream();if(!stream||!stream->openedOk())return false;
 stream->setPosition(0);stream->truncate();juce::WavAudioFormat format;
 std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(),a->rate,unsigned(a->channels()),24,{},0));
 if(!writer)return false;stream.release();
 constexpr int chunk=4096;juce::AudioBuffer<float> b(a->channels(),chunk);
 for(int offset=0;offset<a->size();offset+=chunk){int n=std::min(chunk,a->size()-offset);for(int c=0;c<a->channels();++c)b.copyFrom(c,0,a->ch[c].data()+offset,n);if(!writer->writeFromAudioSampleBuffer(b,0,n))return false;}
 writer.reset();return true;
}
void MVEditor::chooseSave(){
 chooser=std::make_unique<juce::FileChooser>("Guardar audio procesado",juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("MVOCAL-render.wav"),"*.wav");
 auto snapshot=rendered;
 chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe=juce::Component::SafePointer<MVEditor>(this),snapshot](const juce::FileChooser& c){if(!safe||c.getResult()==juce::File{})return;if(safe->rendered!=snapshot){safe->setStatus("Las zonas cambiaron. Vuelve a renderizar.");return;}auto f=c.getResult().withFileExtension(".wav");safe->setStatus(safe->writeWav(f)?"Exportado: "+f.getFileName():"No se pudo guardar WAV.");});
}
void MVEditor::performDrag(){if(!dragFile.existsAsFile()){setStatus("Pulsa RENDER primero.");return;}if(!juce::DragAndDropContainer::performExternalDragDropOfFiles({dragFile.getFullPathName()},false,&drag))setStatus("FL Studio no aceptó el drag. Usa SAVE WAV e importa el archivo.");}
void MVEditor::timerCallback(){
 if(captureActive){int n=processor.capturedSamples();if(!processor.isCapturing())completeCapture();else if(processor.captureRate()>0)setStatus("REC  •  "+timeText(n/processor.captureRate())+" / 120 s");}
 if(job.valid()&&job.wait_for(std::chrono::seconds(0))==std::future_status::ready){try{auto a=job.get();if(jobRevision==model.revision&&a.size()>0){rendered=std::make_shared<const mv::Audio>(std::move(a));renderedRevision=jobRevision;completeAction(pending);}else setStatus("Edición modificada durante el render. Renderiza de nuevo.");}catch(...){setStatus("Error de procesamiento. Prueba con un clip más corto.");}}
 refresh();updateButtons();wave.repaint(); 
}
juce::Rectangle<float> WaveView::plot()const{return getLocalBounds().toFloat().reduced(12).withTrimmedTop(23).withTrimmedBottom(26);}
std::pair<int,int> WaveView::visible()const{if(!source)return {0,1};int n=source->size();int length=juce::jlimit(1,n,int(n/zoom));int start=int(offset*(n-length));return {start,start+length};}
int WaveView::toSample(float x)const{auto p=plot();auto [a,b]=visible();return juce::jlimit(a,b,int(a+(b-a)*juce::jlimit(0.f,1.f,(x-p.getX())/std::max(1.f,p.getWidth()))));}
float WaveView::toX(int sample)const{auto p=plot();auto [a,b]=visible();return p.getX()+p.getWidth()*float(sample-a)/std::max(1,b-a);}
void WaveView::setSource(std::shared_ptr<const mv::Audio> a){
 source=std::move(a);peaks.clear();phrases.clear();zoom=1;offset=0;displayPeak=.025f;dragStart=dragEnd=-1;editor.zoom.setValue(1,juce::dontSendNotification);editor.scroll.setValue(0,juce::dontSendNotification);
 if(source){phrases=mv::analyse(*source);constexpr int step=128;for(int i=0;i<source->size();i+=step){float min=0,max=0;for(auto& c:source->ch)for(int j=i;j<std::min(source->size(),i+step);++j){min=std::min(min,c[j]);max=std::max(max,c[j]);}peaks.emplace_back(min,max);displayPeak=std::max(displayPeak,std::max(std::abs(min),std::abs(max)));}}
 repaint();
}
void WaveView::paint(juce::Graphics& g){
 auto bounds=getLocalBounds().toFloat();g.setColour(inset);g.fillRoundedRectangle(bounds,12);g.setColour(fileOver?mint:line);g.drawRoundedRectangle(bounds.reduced(.5f),12,fileOver?2.0f:1.0f);
 auto r=plot();float mid=r.getCentreY(),amp=r.getHeight()*.45f;
 if(!source){
 g.setColour(line);g.drawHorizontalLine(int(mid),r.getX(),r.getRight());g.setColour(white);g.setFont(font(20,true));g.drawText("DROP YOUR VOCAL",getLocalBounds().reduced(20).translated(0,-18),juce::Justification::centred);
 g.setColour(muted);g.setFont(font(13));g.drawText("Arrastra un WAV aquí, pulsa IMPORT o captura desde el Mixer.",getLocalBounds().reduced(20).translated(0,14),juce::Justification::centred);return;}
 auto [first,last]=visible();g.setColour(muted);g.setFont(font(11));
 double duration=(last-first)/source->rate,desired=duration/8.,step=std::pow(10.,std::floor(std::log10(std::max(.0001,desired))));if(desired/step>5)step*=10;else if(desired/step>2)step*=5;else if(desired/step>1)step*=2;
 for(double t=std::ceil(first/source->rate/step)*step;t<=last/source->rate;t+=step){float x=toX(int(t*source->rate));g.setColour(line.withAlpha(.65f));g.drawVerticalLine(int(x),r.getY(),r.getBottom());g.setColour(muted);g.drawText(juce::String(t,step<1?2:1)+"s",int(x+4),6,63,20,juce::Justification::centredLeft);}
 g.setColour(line);g.drawHorizontalLine(int(mid),r.getX(),r.getRight());
 // Phrase detection strip, independently of edit regions.
 for(auto p:phrases){float x=std::max(r.getX(),toX(p.begin)),end=std::min(r.getRight(),toX(p.end));if(end>x){g.setColour(mint.withAlpha(.30f));g.fillRoundedRectangle(x,r.getBottom()+8,end-x,4,2);}}
 for(size_t i=0;i<editor.model.zones.size();++i){auto z=editor.model.zones[i];float x=std::max(r.getX(),toX(z.begin)),end=std::min(r.getRight(),toX(z.end));if(end<=x)continue;auto c=colorFor(z.fx);g.setColour(c.withAlpha(int(i)==editor.selected?.31f:.16f));g.fillRect(x,r.getY(),end-x,r.getHeight());g.setColour(c);g.fillRect(x,r.getY(),end-x,3.0f);if(int(i)==editor.selected)g.drawRect(x,r.getY(),end-x,r.getHeight(),1.4f);
 if(end-x>36){g.setFont(font(10,true));g.drawFittedText(mv::specs[int(z.fx)].name,int(x+4),int(r.getY()+5),int(end-x-8),18,juce::Justification::centredLeft,1);}
 }
 for(int px=int(r.getX());px<int(r.getRight());++px){int a=toSample(float(px))/128,b=toSample(float(px+1))/128;float lo=0,hi=0;
 for(int k=a;k<=b&&k<int(peaks.size());++k){lo=std::min(lo,peaks[size_t(k)].first);hi=std::max(hi,peaks[size_t(k)].second);}
 int sample=toSample(float(px));juce::Colour c=white.withAlpha(.68f);for(auto it=editor.model.zones.rbegin();it!=editor.model.zones.rend();++it)if(sample>=it->begin&&sample<it->end){c=colorFor(it->fx);break;}
 g.setColour(c);g.drawVerticalLine(px,mid-std::min(1.f,hi/displayPeak)*amp,mid-std::max(-1.f,lo/displayPeak)*amp+1);}
 if(dragStart>=0&&dragEnd>=0){float a=toX(std::min(dragStart,dragEnd)),b=toX(std::max(dragStart,dragEnd));g.setColour(colorFor(editor.brush).withAlpha(.35f));g.fillRect(a,r.getY(),b-a,r.getHeight());g.setColour(colorFor(editor.brush));g.drawRect(a,r.getY(),b-a,r.getHeight(),1.5f);}
 if(editor.processor.isAuditioning()){float x=toX(int(editor.processor.auditionPosition()*source->rate));if(x>=r.getX()&&x<=r.getRight()){g.setColour(mint);g.drawVerticalLine(int(x),r.getY(),r.getBottom()+18);g.fillEllipse(x-3,r.getY()-4,6,6);}}
 g.setColour(muted);g.setFont(font(10));g.drawText("Frases detectadas  •  doble clic para pintar",int(r.getX()),getHeight()-18,300,15,juce::Justification::centredLeft);
}
void WaveView::mouseDown(const juce::MouseEvent& e){
 if(!source||!plot().contains(e.position))return;editor.grabKeyboardFocus();int at=toSample(e.position.x),hit=-1;
 for(int i=int(editor.model.zones.size())-1;i>=0;--i){auto z=editor.model.zones[size_t(i)];if(at>=z.begin&&at<z.end){hit=i;break;}}
 if(e.mods.isRightButtonDown()||editor.eraseEnabled){editor.deleteZone(hit);return;}
 if(e.getNumberOfClicks()>1)return;
 dragStart=dragEnd=at;repaint();
}
void WaveView::mouseDrag(const juce::MouseEvent& e){if(dragStart<0)return;dragEnd=toSample(e.position.x);repaint();}
void WaveView::mouseUp(const juce::MouseEvent& e){
 if(dragStart<0)return;int a=dragStart,b=toSample(e.position.x);dragStart=dragEnd=-1;
 if(e.getDistanceFromDragStart()<4){int hit=-1;for(int i=int(editor.model.zones.size())-1;i>=0;--i){auto z=editor.model.zones[size_t(i)];if(a>=z.begin&&a<z.end){hit=i;break;}}editor.selectZone(hit);repaint();return;}
 if(b<a)std::swap(a,b);
 if(editor.snapEnabled&&source){auto snap=[this](int v){int result=v,dist=int(source->rate*.1);for(auto p:phrases)for(int edge:{p.begin,p.end})if(std::abs(v-edge)<dist){result=edge;dist=std::abs(v-edge);}return result;};a=snap(a);b=snap(b);}
 editor.addZone(a,b);repaint();
}
void WaveView::mouseDoubleClick(const juce::MouseEvent& e){if(!source||editor.eraseEnabled)return;int at=toSample(e.position.x);for(auto p:phrases)if(at>=p.begin&&at<p.end){editor.addZone(p.begin,p.end);return;}}
void WaveView::mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails& wheel){editor.zoom.setValue(juce::jlimit(1.,12.,editor.zoom.getValue()+wheel.deltaY*3));}

// The waveform is also an explicit drop target. Finder drops over the waveform
// reach the same file-loading path as the IMPORT button and editor background.
bool WaveView::isInterestedInFileDrag(const juce::StringArray& files){return editor.isInterestedInFileDrag(files);}
void WaveView::fileDragEnter(const juce::StringArray& files,int,int){fileOver=isInterestedInFileDrag(files);repaint();}
void WaveView::fileDragExit(const juce::StringArray&){fileOver=false;repaint();}
void WaveView::filesDropped(const juce::StringArray& files,int x,int y){fileOver=false;repaint();editor.filesDropped(files,x,y);}
