#pragma once

#include "Genome.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <thread>

namespace darwin {

class PhysicalParameter final : public juce::RangedAudioParameter {
public:
    PhysicalParameter(const juce::ParameterID& id, GeneSpec spec, float initial)
        : RangedAudioParameter(id, spec.name, juce::AudioProcessorParameterWithIDAttributes{}),
          spec_(spec),
          range_(spec.minimum, spec.maximum,
                 [spec](float, float, float unit) { return spec.denormalise(unit); },
                 [spec](float, float, float value) { return spec.normalise(value); }),
          value_(initial), initial_(initial)
    {
    }

    float physical() const noexcept { return value_.load(); }
    void setPhysical(float value) noexcept { value_.store(spec_.clamp(value)); }

    float getValue() const override { return spec_.normalise(physical()); }
    void setValue(float value) override { setPhysical(spec_.denormalise(value)); }
    float getDefaultValue() const override { return spec_.normalise(initial_); }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range_; }
    juce::String getText(float value, int maximumLength) const override
    {
        const juce::String label(spec_.denormalise(value), spec_.maximum > 1000 ? 1 : 3);
        return maximumLength > 0 ? label.substring(0, maximumLength) : label;
    }
    float getValueForText(const juce::String& text) const override { return spec_.normalise(text.getFloatValue()); }

private:
    GeneSpec spec_;
    juce::NormalisableRange<float> range_;
    std::atomic<float> value_;
    float initial_;
};

class Parameters {
public:
    explicit Parameters(juce::AudioProcessor& processor)
    {
        const auto defaults = Genome::fromPatch(factoryPatches().front().patch);
        for (std::size_t i = 0; i < geneCount; ++i) {
            const auto gene = static_cast<Gene>(i);
            const auto spec = geneSpecs()[i];
            const juce::ParameterID id(spec.id, 1);
            if (spec.scale == Scale::choice) {
                const juce::StringArray names = gene == Gene::filterMode
                    ? juce::StringArray{"Low-pass", "High-pass", "Band-pass"}
                    : juce::StringArray{"Sine", "Triangle", "Saw", "Square", "Pulse", "Noise"};
                auto p = std::make_unique<juce::AudioParameterChoice>(id, spec.name, names, int(defaults.get(gene)));
                choices_[i] = p.get();
                parameters_[i] = p.get();
                processor.addParameter(p.release());
            } else {
                auto p = std::make_unique<PhysicalParameter>(id, spec, defaults.get(gene));
                floats_[i] = p.get();
                parameters_[i] = p.get();
                processor.addParameter(p.release());
            }
        }
    }

    bool read(Genome& output) const noexcept
    {
        const auto start = epoch_.load();
        if ((start & 1U) != 0) return false;
        Genome snapshot;
        for (std::size_t i = 0; i < geneCount; ++i)
            snapshot.values[i] = choices_[i] != nullptr ? float(choices_[i]->getIndex()) : floats_[i]->physical();
        if (start != epoch_.load()) return false;
        output = snapshot;
        return true;
    }

    Genome current() const noexcept
    {
        Genome output;
        while (!read(output)) std::this_thread::yield();
        return output;
    }

    bool tryApply(const Genome& genome) noexcept
    {
        auto previous = epoch_.load();
        if ((previous & 1U) != 0 || !epoch_.compare_exchange_strong(previous, previous + 1U)) return false;
        for (std::size_t i = 0; i < geneCount; ++i) {
            if (floats_[i] != nullptr) floats_[i]->setPhysical(genome.values[i]);
            else static_cast<juce::AudioProcessorParameter*>(choices_[i])->setValue(geneSpecs()[i].normalise(genome.values[i]));
        }
        epoch_.store(previous + 2U);
        return true;
    }

    void apply(const Genome& genome, bool notify)
    {
        while (!tryApply(genome)) std::this_thread::yield();
        if (notify) {
            for (auto* parameter : parameters_) {
                auto& p = static_cast<juce::AudioProcessorParameter&>(*parameter);
                p.sendValueChangedMessageToListeners(p.getValue());
            }
        }
    }

    juce::RangedAudioParameter& get(Gene gene) const noexcept
    {
        return *parameters_[static_cast<std::size_t>(gene)];
    }

private:
    static_assert(std::atomic<unsigned>::is_always_lock_free && std::atomic<float>::is_always_lock_free);
    std::array<juce::AudioParameterChoice*, geneCount> choices_ {};
    std::array<PhysicalParameter*, geneCount> floats_ {};
    std::array<juce::RangedAudioParameter*, geneCount> parameters_ {};
    std::atomic<unsigned> epoch_ {0};
};

} // namespace darwin
