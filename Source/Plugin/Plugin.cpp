#include "Synth.h"
#include "Lab.h"
#include "LabStyle.h"
#include "Parameters.h"
#include "ProjectState.h"
#include "../Shared/GenomeJson.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <charconv>

namespace {

class Processor final : public juce::AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
                  parameters_(*this) {}

    const juce::String getName() const override { return "Darwin Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 24.0; }

    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        return layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || layout.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
    }

    void prepareToPlay(double sampleRate, int) override
    {
        appliedPatch_.reset();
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
    int getCurrentProgram() override { return program_.load(std::memory_order_relaxed); }
    void setCurrentProgram(int index) override
    {
        if (index < 0 || index >= getNumPrograms()) return;
        program_.store(index, std::memory_order_relaxed);
        requestedProgram_.store(index, std::memory_order_release);
        applyRequestedProgram();
    }
    const juce::String getProgramName(int index) override
    {
        if (index < 0 || index >= getNumPrograms()) return {};
        return darwin::factoryPatches()[index].name.data();
    }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& output) override
    {
        const std::lock_guard lock(lab.control);
        darwin::project::encode({liveGenome(), getCurrentProgram(), lab.session}, output);
    }

    void setStateInformation(const void* data, int size) override
    {
        auto state = darwin::project::decode(data, size);
        if (!state) return;
        const std::lock_guard lock(lab.control);
        requestedProgram_.store(-1, std::memory_order_release);
        parameters_.apply(state->active, false);
        program_.store(state->factory, std::memory_order_relaxed);
        lab.stop();
        lab.session = std::move(state->lab);
        ++lab.revision;
    }

    void useFactory(int index)
    {
        if (index < 0 || index >= getNumPrograms()) return;
        program_.store(index, std::memory_order_relaxed);
        useGenome(darwin::Genome::fromPatch(darwin::factoryPatches()[index].patch));
    }

    void useGenome(const darwin::Genome& genome)
    {
        requestedProgram_.store(-1, std::memory_order_release);
        parameters_.apply(genome, true);
    }

    darwin::Genome liveGenome() const
    {
        const int pending = requestedProgram_.load(std::memory_order_acquire);
        return pending >= 0 ? darwin::Genome::fromPatch(darwin::factoryPatches()[pending].patch)
                            : parameters_.current();
    }

    juce::RangedAudioParameter& geneParameter(darwin::Gene gene) noexcept { return parameters_.get(gene); }

private:
    void applyRequestedProgram() noexcept
    {
        const int program = requestedProgram_.exchange(-1, std::memory_order_acq_rel);
        if (program < 0) return;
        if (!parameters_.tryApply(darwin::Genome::fromPatch(darwin::factoryPatches()[program].patch))) {
            int empty = -1;
            requestedProgram_.compare_exchange_strong(empty, program);
        }
    }

    void updatePatch() noexcept
    {
        applyRequestedProgram();
        darwin::Genome snapshot;
        if (parameters_.read(snapshot) && (!appliedPatch_ || !(*appliedPatch_ == snapshot))) {
            synth_.setPatch(snapshot.toPatch());
            appliedPatch_ = snapshot;
        }
    }

    static_assert(std::atomic<int>::is_always_lock_free);
    darwin::Synth synth_;
    darwin::Parameters parameters_;
    std::atomic<int> program_ {0}, requestedProgram_ {-1};
    std::optional<darwin::Genome> appliedPatch_;

public:
    darwin::Lab lab;
};

#include "LabEditor.inc"

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
