#pragma once
#include "Processor.h"
#include <future>
class MVEditor;
class WaveView final : public juce::Component, public juce::FileDragAndDropTarget {
public:
 explicit WaveView(MVEditor& e):editor(e){}
 void setSource(std::shared_ptr<const mv::Audio>);
 bool isInterestedInFileDrag(const juce::StringArray&) override;
 void fileDragEnter(const juce::StringArray&,int,int) override;
 void fileDragExit(const juce::StringArray&) override;
 void filesDropped(const juce::StringArray&,int,int) override;
 void paint(juce::Graphics&) override;
 void mouseDown(const juce::MouseEvent&) override;
 void mouseDrag(const juce::MouseEvent&) override;
 void mouseUp(const juce::MouseEvent&) override;
 void mouseDoubleClick(const juce::MouseEvent&) override;
 void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&) override;
 float zoom=1,offset=0;
private:
 MVEditor& editor;
 std::shared_ptr<const mv::Audio> source;
 std::vector<std::pair<float,float>> peaks;
 std::vector<mv::Phrase> phrases;
 int dragStart=-1,dragEnd=-1;
 bool fileOver=false;
 float displayPeak=1.0f;
 int toSample(float) const;
 float toX(int) const;
 std::pair<int,int> visible()const;
 juce::Rectangle<float> plot()const;
};
class DragButton : public juce::TextButton {
public:
 DragButton():juce::TextButton("DRAG TO FL"){}
 std::function<void()> dragAction;
 void mouseDrag(const juce::MouseEvent& e) override { if(!started&&e.getDistanceFromDragStart()>5){started=true;if(dragAction)dragAction();} }
 void mouseDown(const juce::MouseEvent& e) override {started=false;juce::TextButton::mouseDown(e);}
private: bool started=false;
};
class MVEditor final : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget {
public:
 explicit MVEditor(MVProcessor&);
 ~MVEditor()override;
 void paint(juce::Graphics&)override;
 void resized()override;
 bool isInterestedInFileDrag(const juce::StringArray&)override;
 void filesDropped(const juce::StringArray&,int,int)override;
 void addZone(int,int);
 void selectZone(int);
 void deleteZone(int);
 bool keyPressed(const juce::KeyPress&)override;
 void setStatus(juce::String);
 MVProcessor& processor;
 MVProcessor::State model;
 mv::Fx brush=mv::Fx::reverb;
 int selected=-1;
 bool snapEnabled=true,eraseEnabled=false;
private:
 friend class WaveView;
 enum class Action {render,preview,save};
 class Style;
 std::unique_ptr<Style> style;
 WaveView wave;
 juce::AudioFormatManager formats;
 juce::TextButton open{"IMPORT"}, capture{"CAPTURE"}, play{"PREVIEW"}, stop{"STOP"}, loop{"LOOP"}, snap{"SNAP"}, erase{"ERASER"}, undo{"UNDO"}, redo{"REDO"}, clear{"CLEAR"}, render{"RENDER"}, save{"SAVE WAV"};
 DragButton drag;
 std::array<juce::TextButton,7> fxButtons;
 std::array<juce::Slider,3> sliders;
 std::array<juce::Label,3> sliderLabels;
 juce::Slider zoom,scroll;
 juce::Label status,detail,clipName;
 std::unique_ptr<juce::FileChooser> chooser;
 std::vector<std::vector<mv::Zone>> past,future;
 std::shared_ptr<const mv::Audio> rendered;
 uint64_t renderedRevision=0,jobRevision=0;
 std::future<mv::Audio> job;
 Action pending=Action::render;
 juce::File dragFile;
 bool captureActive=false,updating=false;
 bool dryPreview=false;
 juce::TextButton dry{"A/B WET"};
 void timerCallback()override;
 void refresh(bool force=false);
 void updateInspector();
 void updateButtons();
 void changeZones(std::vector<mv::Zone>,bool history=true);
 void parameterChanged();
 void load(const juce::File&);
 void captureToggle();
 void completeCapture();
 void requestRender(Action);
 void completeAction(Action);
 bool writeWav(const juce::File&);
 void chooseSave();
 void performDrag();
 void stepHistory(bool back);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MVEditor)
};
