#include "Genome.h"
#include "ProjectTests.h"
#include "EditorTests.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cmath>
#include <thread>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace {

void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

juce::AudioProcessorParameter& parameter(juce::AudioProcessor& processor, std::string_view id)
{
    for (auto* p : processor.getParameters()) {
        if (const auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*>(p))
            if (named->paramID == id.data()) return *p;
    }
    throw std::runtime_error("parameter ID missing");
}

double render(juce::AudioProcessor& processor, int block, double sampleRate)
{
    processor.prepareToPlay(sampleRate, block);
    double energy = 0;
    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    for (int i = 0; i < 48; ++i) {
        if (i == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.86f), block - 1);
        processor.processBlock(audio, midi);
        for (int c = 0; c < 2; ++c) {
            for (int j = 0; j < block; ++j) {
                const auto sample = audio.getSample(c, j);
                require(std::isfinite(sample) && std::abs(sample) <= .9801f, "invalid host sample");
                if (i == 0 && j < block - 1) require(sample == 0, "MIDI offset rendered early");
                energy += sample * sample;
            }
        }
    }
    processor.releaseResources();
    return energy;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "project") return verifyProjectState() ? 0 : 1;
    try {
        const juce::ScopedJuceInitialiser_GUI gui;
        const std::unique_ptr<juce::AudioProcessor> first(createPluginFilter());
        if (argc >= 2 && std::string_view(argv[1]) == "editor") {
            const auto capture = argc >= 3
                ? juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2]))
                : juce::File{};
            return verifyEditor(*first, capture) ? 0 : 1;
        }
        const std::unique_ptr<juce::AudioProcessor> again(createPluginFilter());
        require(first->getParameters().size() == darwin::geneCount, "missing host parameters");
        for (const auto& spec : darwin::geneSpecs())
            require(parameter(*first, spec.id).isDiscrete() == (spec.scale == darwin::Scale::choice),
                    "parameter automation type mismatch");
        first->setCurrentProgram(2);
        auto& cutoff = parameter(*first, "cutoff");
        cutoff.setValueNotifyingHost(.42f);
        auto& gain = parameter(*first, "gain");
        gain.setValueNotifyingHost(.57f);
        const double original = render(*first, 127, 48000.0);
        require(original > .001, "host render silent");
        juce::MemoryBlock state;
        first->getStateInformation(state);
        again->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        auto& restored = parameter(*again, "cutoff");
        require(restored.getValue() == cutoff.getValue(), "automated cutoff was not restored");
        require(render(*again, 127, 48000.0) == original, "restored state changed render");
        again->setStateInformation(state.getData(), static_cast<int>(state.getSize()) - 1);
        require(restored.getValue() == cutoff.getValue(), "truncated state altered parameters");
        parameter(*again, "gain").setValueNotifyingHost(0);
        require(render(*again, 64, 96000.0) == 0, "gain automation didn't mute output");
        juce::MemoryBlock legacy;
        {
            juce::MemoryOutputStream writer(legacy, false);
            writer.writeInt(1);
            writer.writeInt(5);
        }
        require(legacy.getSize() == 8, "invalid legacy test fixture");
        again->setStateInformation(legacy.getData(), static_cast<int>(legacy.getSize()));
        require(again->getCurrentProgram() == 5, "legacy state migration changed program");
        require(render(*again, 256, 44100.0) > .001, "legacy preset did not restore audio");
        const auto low = darwin::Genome::fromPatch(darwin::factoryPatches()[0].patch);
        const auto high = darwin::Genome::fromPatch(darwin::factoryPatches()[5].patch);
        std::atomic<bool> done {false};
        std::thread writer([&] {
            for (int i = 0; i < 4000; ++i) again->setCurrentProgram(i % 2 == 0 ? 0 : 5);
            done.store(true);
        });
        bool coherent = true;
        do {
            juce::MemoryBlock current;
            again->getStateInformation(current);
            const auto snapshot = darwin::project::decode(current.getData(), static_cast<int>(current.getSize()));
            if (!snapshot || (!(snapshot->active == low) && !(snapshot->active == high))) coherent = false;
        } while (!done.load());
        writer.join();
        require(coherent, "host state observed a torn parameter batch");
        std::cout << "Hosted MIDI offsets, 30 parameters, automation, exact state round-trip and legacy state passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
