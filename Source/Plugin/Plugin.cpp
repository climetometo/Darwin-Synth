#include "Synth.h"
#include "Lab.h"
#include "../Shared/GenomeJson.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <charconv>

namespace {

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "Darwin Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 7.0; }

    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        return layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || layout.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
    }

    void prepareToPlay(double sampleRate, int) override
    {
        appliedProgram_ = -2;
        liveVersion_ = 0;
        updatePatch();
        synth_.prepare(sampleRate);
        lab.preview.prepare(sampleRate);
    }

    void releaseResources() override { reset(); }
    void reset() override
    {
        synth_.reset();
        lab.stop();
    }

    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int channels = audio.getNumChannels();
        if (channels == 0) return;

        updatePatch();

        auto* left = audio.getWritePointer(0);
        auto* right = channels == 2 ? audio.getWritePointer(1) : nullptr;
        const int samples = audio.getNumSamples();
        int offset = 0;
        for (const auto event : midi) {
            if (event.numBytes != 3 || event.data[0] < 0x80 || event.data[0] >= 0xf0) continue;
            const int status = event.data[0] & 0xf0;
            if (status != 0x80 && status != 0x90 && status != 0xb0 && status != 0xe0) continue;
            const int at = juce::jlimit(offset, samples, event.samplePosition);
            if (at > offset)
                synth_.render(left + offset, right != nullptr ? right + offset : nullptr, at - offset);
            const int channel = event.data[0] & 0xf;
            const int first = event.data[1] & 0x7f, second = event.data[2] & 0x7f;
            switch (status) {
                case 0x80: synth_.noteOff(channel, first); break;
                case 0x90: synth_.noteOn(channel, first, static_cast<float>(second) / 127.0f); break;
                case 0xb0: synth_.controlChange(channel, first, second); break;
                case 0xe0: synth_.pitchWheel(channel, first | (second << 7)); break;
                default: break;
            }
            offset = at;
        }
        if (samples > offset)
            synth_.render(left + offset, right != nullptr ? right + offset : nullptr, samples - offset);
        lab.preview.mix(left, right, samples);
        midi.clear();
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return darwin::factoryPatchCount; }
    int getCurrentProgram() override { return std::max(0, program_.load(std::memory_order_relaxed)); }
    void setCurrentProgram(int index) override
    {
        if (index >= 0 && index < getNumPrograms()) program_.store(index, std::memory_order_relaxed);
    }
    const juce::String getProgramName(int index) override
    {
        if (index < 0 || index >= getNumPrograms()) return {};
        return darwin::factoryPatches()[index].name.data();
    }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& output) override
    {
        juce::MemoryOutputStream stream(output, false);
        stream.writeInt(1);
        stream.writeInt(getCurrentProgram());
    }
    void setStateInformation(const void* data, int size) override
    {
        if (data == nullptr || size != 8) return;
        juce::MemoryInputStream stream(data, static_cast<std::size_t>(size), false);
        if (stream.readInt() == 1) setCurrentProgram(stream.readInt());
    }
    void useGenome(const darwin::Genome& genome)
    {
        custom_.publish(genome);
        program_.store(-1, std::memory_order_release);
    }

    darwin::Genome liveGenome() const
    {
        const int program = program_.load(std::memory_order_acquire);
        if (program >= 0) return darwin::Genome::fromPatch(darwin::factoryPatches()[program].patch);
        darwin::Genome snapshot = darwin::Genome::fromPatch({});
        unsigned version = 0;
        custom_.read(snapshot, version);
        return snapshot;
    }

private:
    void updatePatch()
    {
        const int program = program_.load(std::memory_order_acquire);
        if (program >= 0) {
            if (program != appliedProgram_) synth_.setPatch(darwin::factoryPatches()[program].patch);
            appliedProgram_ = program;
            liveVersion_ = 0;
            return;
        }
        darwin::Genome snapshot;
        if (custom_.read(snapshot, liveVersion_)) {
            synth_.setPatch(snapshot.toPatch());
            appliedProgram_ = -1;
        }
    }

    static_assert(std::atomic<int>::is_always_lock_free);
    darwin::Synth synth_;
    darwin::PatchChannel custom_;
    std::atomic<int> program_ {0};
    int appliedProgram_ = -2;
    unsigned liveVersion_ = 0;

public:
    darwin::Lab lab;
};

#include "LabEditor.inc"

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
