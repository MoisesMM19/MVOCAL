#include "../Source/Editor.h"
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
juce::Component* findWave(juce::Component& c) {
    if (c.getComponentID() == "mvocal.waveform") return &c;
    for (auto* child : c.getChildren())
        if (auto* found = findWave(*child)) return found;
    return nullptr;
}
}

int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    try {
        juce::TemporaryFile temp(".wav");
        auto stream = temp.getFile().createOutputStream();
        require(stream && stream->openedOk(), "WAV stream failed");
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer(
            format.createWriterFor(stream.get(), 48000.0, 1, 24, {}, 0));
        require(bool(writer), "WAV writer failed");
        stream.release();
        juce::AudioBuffer<float> samples(1, 48000);
        for (int i = 0; i < samples.getNumSamples(); ++i)
            samples.setSample(0, i, 0.2f * std::sin(float(2 * mv::pi * 220 * i / 48000.0)));
        require(writer->writeFromAudioSampleBuffer(samples, 0, samples.getNumSamples()), "WAV write failed");
        writer.reset();

        MVProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> editorBase(proc.createEditor());
        auto* editor = dynamic_cast<MVEditor*>(editorBase.get());
        require(editor != nullptr, "Editor missing");
        editor->setVisible(true);
        auto* wave = findWave(*editor);
        require(wave && wave->getParentComponent() == editor, "Waveform is not attached to editor");
        require(wave->isVisible() && wave->getWidth() > 0 && wave->getHeight() > 0,
                "Waveform must be visible and have a nonempty layout");
        require(editor->getComponentAt(wave->getBounds().getCentre()) == wave,
                "Waveform must receive mouse events");
        auto* drop = dynamic_cast<juce::FileDragAndDropTarget*>(wave);
        require(drop != nullptr, "Waveform not a file drop target");
        juce::StringArray files { temp.getFile().getFullPathName() };
        require(drop->isInterestedInFileDrag(files), "Waveform refused WAV drop");
        auto empty = wave->createComponentSnapshot(wave->getLocalBounds(), true);
        drop->filesDropped(files, wave->getWidth()/2, wave->getHeight()/2);
        auto model = proc.state();
        require(model.audio && model.audio->size() == 48000, "WAV did not reach editor model");
        auto loaded = wave->createComponentSnapshot(wave->getLocalBounds(), true);
        int visibleSamples = 0, changed = 0;
        for (int y = 45; y < loaded.getHeight() - 45; ++y)
            for (int x = 25; x < loaded.getWidth() - 25; ++x) {
                auto p = loaded.getPixelAt(x,y);
                if (p.getBrightness() > .40f) ++visibleSamples;
                if (p != empty.getPixelAt(x,y)) ++changed;
            }
        require(visibleSamples > 500 && changed > 1000, "Audio did not produce visible waveform pixels");
        editor->addZone(5000, 12000);
        require(proc.state().zones.size() == 1, "Cannot paint effect zone after import");
        require(proc.state().zones[0].begin == 5000 && proc.state().zones[0].end == 12000,
                "Incorrect zone bounds");
        editorBase.reset();
        std::cout << "Editor: visible waveform, WAV drop, waveform pixels and zone editing passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Editor regression: " << e.what() << '\n';
        return 1;
    }
}
