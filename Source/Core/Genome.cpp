#include "Genome.h"

#include <algorithm>
#include <cmath>

namespace darwin {
namespace {

using S = Scale;
using L = Linkage;
constexpr std::array<GeneSpec, geneCount> specs {{
    {"osc_a_wave", "Oscillator A", 0, 5, S::choice, L::oscillator},
    {"osc_b_wave", "Oscillator B", 0, 5, S::choice, L::oscillator},
    {"osc_a_ratio", "Pitch A", .25f, 8, S::log, L::oscillator},
    {"osc_b_ratio", "Pitch B", .25f, 8, S::log, L::oscillator},
    {"detune", "Detune", -60, 60, S::linear, L::oscillator},
    {"mix", "Oscillator Mix", 0, 1, S::linear, L::oscillator},
    {"pulse_width", "Pulse Width", .08f, .92f, S::linear, L::oscillator},
    {"fm", "FM", 0, .85f, S::linear, L::oscillator},
    {"amp_attack", "Amp Attack", .002f, 6, S::log, L::amplitude},
    {"amp_decay", "Amp Decay", .003f, 8, S::log, L::amplitude},
    {"amp_sustain", "Amp Sustain", 0, 1, S::linear, L::amplitude},
    {"amp_release", "Amp Release", .005f, 10, S::log, L::amplitude},
    {"filter_attack", "Filter Attack", .002f, 6, S::log, L::filter},
    {"filter_decay", "Filter Decay", .003f, 8, S::log, L::filter},
    {"filter_sustain", "Filter Sustain", 0, 1, S::linear, L::filter},
    {"filter_release", "Filter Release", .005f, 10, S::log, L::filter},
    {"filter_mode", "Filter Mode", 0, 2, S::choice, L::filter},
    {"cutoff", "Cutoff", 25, 20000, S::log, L::filter},
    {"resonance", "Resonance", .5f, 7, S::log, L::filter},
    {"filter_depth", "Filter Envelope", -5, 5, S::linear, L::filter},
    {"lfo_rate", "LFO Rate", .05f, 18, S::log, L::modulation},
    {"vibrato", "Vibrato", 0, 100, S::linear, L::modulation},
    {"lfo_depth", "LFO Filter", 0, 3, S::linear, L::modulation},
    {"drive", "Drive", 0, 1, S::linear, L::effects},
    {"chorus", "Chorus", 0, .7f, S::linear, L::effects},
    {"delay", "Delay Mix", 0, .7f, S::linear, L::effects},
    {"delay_time", "Delay Time", .06f, .85f, S::log, L::effects},
    {"feedback", "Delay Feedback", 0, .72f, S::linear, L::effects},
    {"reverb", "Reverb", 0, .72f, S::linear, L::effects},
    {"gain", "Output", 0, 1, S::linear, L::output}
}};

} // namespace

const std::array<GeneSpec, geneCount>& geneSpecs() noexcept { return specs; }

float GeneSpec::clamp(float value) const noexcept
{
    const float bounded = std::clamp(std::isfinite(value) ? value : minimum, minimum, maximum);
    return scale == Scale::choice ? std::round(bounded) : bounded;
}

float GeneSpec::normalise(float value) const noexcept
{
    const float bounded = clamp(value);
    return scale == Scale::log ? std::log(bounded / minimum) / std::log(maximum / minimum)
                               : (bounded - minimum) / (maximum - minimum);
}

float GeneSpec::denormalise(float unit) const noexcept
{
    const float bounded = std::clamp(std::isfinite(unit) ? unit : 0.0f, 0.0f, 1.0f);
    if (bounded == 0.0f) return minimum;
    if (bounded == 1.0f) return maximum;
    return clamp(scale == Scale::log ? minimum * std::pow(maximum / minimum, bounded)
                                     : minimum + bounded * (maximum - minimum));
}

Genome Genome::fromPatch(Patch p) noexcept
{
    p = validated(p);
    return {{float(p.waveA), float(p.waveB), p.ratioA, p.ratioB, p.detuneCents, p.mix, p.pulseWidth, p.fm,
             p.amp.attack, p.amp.decay, p.amp.sustain, p.amp.release,
             p.filterEnvelope.attack, p.filterEnvelope.decay, p.filterEnvelope.sustain, p.filterEnvelope.release,
             float(p.filterMode), p.cutoff, p.resonance, p.filterOctaves, p.lfoHz, p.vibratoCents, p.lfoFilterOctaves,
             p.drive, p.chorus, p.delay, p.delaySeconds, p.feedback, p.reverb, p.gain}};
}

Patch Genome::toPatch() const noexcept
{
    const auto v = [this](Gene gene) { return get(gene); };
    const auto choice = [&v](Gene gene) { return static_cast<int>(specs[static_cast<std::size_t>(gene)].clamp(v(gene))); };
    Patch p;
    p.waveA = static_cast<Wave>(choice(Gene::waveA));
    p.waveB = static_cast<Wave>(choice(Gene::waveB));
    p.ratioA = v(Gene::ratioA); p.ratioB = v(Gene::ratioB); p.detuneCents = v(Gene::detune);
    p.mix = v(Gene::mix); p.pulseWidth = v(Gene::pulse); p.fm = v(Gene::fm);
    p.amp = {v(Gene::attack), v(Gene::decay), v(Gene::sustain), v(Gene::release)};
    p.filterEnvelope = {v(Gene::filterAttack), v(Gene::filterDecay), v(Gene::filterSustain), v(Gene::filterRelease)};
    p.filterMode = static_cast<FilterMode>(choice(Gene::filterMode));
    p.cutoff = v(Gene::cutoff); p.resonance = v(Gene::resonance); p.filterOctaves = v(Gene::filterDepth);
    p.lfoHz = v(Gene::lfoRate); p.vibratoCents = v(Gene::vibrato); p.lfoFilterOctaves = v(Gene::lfoDepth);
    p.drive = v(Gene::drive); p.chorus = v(Gene::chorus); p.delay = v(Gene::delay);
    p.delaySeconds = v(Gene::delayTime); p.feedback = v(Gene::feedback); p.reverb = v(Gene::reverb); p.gain = v(Gene::gain);
    return validated(p);
}

void Genome::set(Gene gene, float value) noexcept
{
    const auto index = static_cast<std::size_t>(gene);
    values[index] = specs[index].clamp(value);
}

} // namespace darwin
