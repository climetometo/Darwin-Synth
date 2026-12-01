#include "Synth.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>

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
        appliedProgram_ = getCurrentProgram();
        synth_.setPatch(darwin::factoryPatches()[appliedProgram_].patch);
        synth_.prepare(sampleRate);
        chordPlaying_ = false;
    }

    void releaseResources() override { reset(); }
    void reset() override
    {
        synth_.reset();
        chordPlaying_ = false;
    }

    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int channels = audio.getNumChannels();
        if (channels == 0) return;

        const int program = getCurrentProgram();
        if (program != appliedProgram_) {
            synth_.setPatch(darwin::factoryPatches()[program].patch);
            appliedProgram_ = program;
        }
        const bool audition = auditionRequested_.load(std::memory_order_relaxed);
        if (audition != chordPlaying_) {
            for (int note : {48, 55, 60, 64}) {
                if (audition) synth_.noteOn(15, note, 0.68f);
                else synth_.noteOff(15, note);
            }
            chordPlaying_ = audition;
        }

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
        midi.clear();
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return darwin::factoryPatchCount; }
    int getCurrentProgram() override { return program_.load(std::memory_order_relaxed); }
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
    void audition(bool enable) { auditionRequested_.store(enable, std::memory_order_relaxed); }

private:
    static_assert(std::atomic<int>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    darwin::Synth synth_;
    std::atomic<int> program_ {0};
    std::atomic<bool> auditionRequested_ {false};
    int appliedProgram_ = -1;
    bool chordPlaying_ = false;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor), processor_(processor)
    {
        for (int i = 0; i < processor_.getNumPrograms(); ++i)
            presets_.addItem(processor_.getProgramName(i), i + 1);
        presets_.setTitle("Factory patch");
        presets_.setSelectedId(processor_.getCurrentProgram() + 1, juce::dontSendNotification);
        presets_.onChange = [this] {
            audition_.setToggleState(false, juce::dontSendNotification);
            processor_.audition(false);
            processor_.setCurrentProgram(presets_.getSelectedId() - 1);
        };
        audition_.setClickingTogglesState(true);
        audition_.onClick = [this] { processor_.audition(audition_.getToggleState()); };
        addAndMakeVisible(presets_);
        addAndMakeVisible(audition_);
        setSize(440, 165);
        startTimerHz(12);
    }

    ~Editor() override { processor_.audition(false); }

    void paint(juce::Graphics& graphics) override
    {
        graphics.fillAll(juce::Colour(0xff111a20));
        graphics.setColour(juce::Colour(0xff9be6d3));
        graphics.setFont(juce::FontOptions(26.0f, juce::Font::bold));
        graphics.drawText("Darwin Synth", 24, 14, 390, 41, juce::Justification::centredLeft);
        graphics.setColour(juce::Colour(0xffb5c5cc));
        graphics.setFont(juce::FontOptions(14.0f));
        graphics.drawText("Play via MIDI or audition a C major chord.", 24, 116, 392, 24,
                          juce::Justification::centredLeft);
    }

    void resized() override
    {
        presets_.setBounds(24, 70, 220, 32);
        audition_.setBounds(258, 70, 158, 32);
    }

private:
    void timerCallback() override
    {
        presets_.setSelectedId(processor_.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    Processor& processor_;
    juce::ComboBox presets_;
    juce::TextButton audition_ {"Audition chord"};
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor; }
