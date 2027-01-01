#pragma once
#include <JuceHeader.h>
#include "Engine.h"
#include <atomic>
#include <mutex>

class MVProcessor final : public juce::AudioProcessor {
public:
 struct State { std::shared_ptr<const mv::Audio> audio; std::vector<mv::Zone> zones; uint64_t revision=0; };
 MVProcessor();
 const juce::String getName() const override { return "MVOCAL"; }
 bool acceptsMidi() const override { return false; }
 bool producesMidi() const override { return false; }
 bool isMidiEffect() const override { return false; }
 double getTailLengthSeconds() const override { return 0; }
 int getNumPrograms() override { return 1; }
 int getCurrentProgram() override { return 0; }
 void setCurrentProgram(int) override {}
 const juce::String getProgramName(int) override { return {}; }
 void changeProgramName(int,const juce::String&) override {}
 bool hasEditor() const override { return true; }
 juce::AudioProcessorEditor* createEditor() override;
 bool isBusesLayoutSupported(const BusesLayout&) const override;
 void prepareToPlay(double,int) override;
 void releaseResources() override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
 void getStateInformation(juce::MemoryBlock&) override;
 void setStateInformation(const void*,int) override;

 State state() const;
 void setAudio(mv::Audio);
 void setZones(std::vector<mv::Zone>);
 bool startCapture();
 void stopCapture();
 bool isCapturing() const { return recording.load(); }
 int capturedSamples() const { return captureCount.load(); }
 double captureRate() const { return currentRate.load(); }
 mv::Audio takeCapture();
 void audition(std::shared_ptr<const mv::Audio>, bool loop);
 void stopAudition();
 bool isAuditioning() const { return playing.load(); }
 double auditionPosition() const { return playSeconds.load(); }
 void toggleLoop(bool enabled) { loopPreview.store(enabled); }
private:
 mutable std::mutex modelMutex;
 State project;
 juce::SpinLock ioLock;
 mv::Audio capture;
 std::atomic<double> currentRate{0},playSeconds{0};
 std::atomic<int> captureCount{0};
 std::atomic<bool> recording{false},playing{false},loopPreview{false};
 std::shared_ptr<const mv::Audio> preview;
 double previewPosition=0;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MVProcessor)
};
