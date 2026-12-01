#include "Patch.h"

#include <algorithm>
#include <cmath>

namespace darwin {
namespace {

float bound(float value, float low, float high, float fallback) noexcept
{
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

void validateEnvelope(EnvelopeSettings& e, const EnvelopeSettings& defaults) noexcept
{
    e.attack = bound(e.attack, 0.002f, 6.0f, defaults.attack);
    e.decay = bound(e.decay, 0.003f, 8.0f, defaults.decay);
    e.sustain = bound(e.sustain, 0.0f, 1.0f, defaults.sustain);
    e.release = bound(e.release, 0.005f, 10.0f, defaults.release);
}

} // namespace

Patch validated(Patch p) noexcept
{
    const Patch defaults;
    if (p.waveA < Wave::sine || p.waveA > Wave::noise) p.waveA = defaults.waveA;
    if (p.waveB < Wave::sine || p.waveB > Wave::noise) p.waveB = defaults.waveB;
    if (p.filterMode < FilterMode::lowPass || p.filterMode > FilterMode::bandPass)
        p.filterMode = defaults.filterMode;
    p.ratioA = bound(p.ratioA, 0.25f, 8.0f, defaults.ratioA);
    p.ratioB = bound(p.ratioB, 0.25f, 8.0f, defaults.ratioB);
    p.detuneCents = bound(p.detuneCents, -60.0f, 60.0f, defaults.detuneCents);
    p.mix = bound(p.mix, 0.0f, 1.0f, defaults.mix);
    p.pulseWidth = bound(p.pulseWidth, 0.08f, 0.92f, defaults.pulseWidth);
    p.fm = bound(p.fm, 0.0f, 0.85f, defaults.fm);
    validateEnvelope(p.amp, defaults.amp);
    validateEnvelope(p.filterEnvelope, defaults.filterEnvelope);
    p.cutoff = bound(p.cutoff, 25.0f, 20000.0f, defaults.cutoff);
    p.resonance = bound(p.resonance, 0.5f, 7.0f, defaults.resonance);
    p.filterOctaves = bound(p.filterOctaves, -5.0f, 5.0f, defaults.filterOctaves);
    p.lfoHz = bound(p.lfoHz, 0.05f, 18.0f, defaults.lfoHz);
    p.vibratoCents = bound(p.vibratoCents, 0.0f, 100.0f, defaults.vibratoCents);
    p.lfoFilterOctaves = bound(p.lfoFilterOctaves, 0.0f, 3.0f, defaults.lfoFilterOctaves);
    p.drive = bound(p.drive, 0.0f, 1.0f, defaults.drive);
    p.chorus = bound(p.chorus, 0.0f, 0.7f, defaults.chorus);
    p.delay = bound(p.delay, 0.0f, 0.7f, defaults.delay);
    p.delaySeconds = bound(p.delaySeconds, 0.06f, 0.85f, defaults.delaySeconds);
    p.feedback = bound(p.feedback, 0.0f, 0.72f, defaults.feedback);
    p.reverb = bound(p.reverb, 0.0f, 0.72f, defaults.reverb);
    p.gain = bound(p.gain, 0.0f, 1.0f, defaults.gain);
    return p;
}

const std::array<FactoryPatch, factoryPatchCount>& factoryPatches() noexcept
{
    static const std::array<FactoryPatch, factoryPatchCount> patches = [] {
        Patch bass;
        bass.waveB = Wave::sine;
        bass.ratioB = 0.5f;
        bass.detuneCents = 0.0f;
        bass.mix = 0.43f;
        bass.amp = {0.005f, 0.19f, 0.55f, 0.11f};
        bass.cutoff = 430.0f;
        bass.resonance = 1.55f;
        bass.filterEnvelope = {0.004f, 0.17f, 0.1f, 0.1f};
        bass.filterOctaves = 2.7f;
        bass.drive = 0.49f;

        Patch pad;
        pad.waveB = Wave::saw;
        pad.detuneCents = -13.0f;
        pad.mix = 0.5f;
        pad.amp = {0.52f, 1.2f, 0.75f, 1.45f};
        pad.filterEnvelope = {0.64f, 1.1f, 0.48f, 1.1f};
        pad.cutoff = 610.0f;
        pad.filterOctaves = 1.5f;
        pad.lfoHz = 0.34f;
        pad.lfoFilterOctaves = 0.46f;
        pad.chorus = 0.49f;
        pad.reverb = 0.44f;
        pad.gain = 0.61f;

        Patch keys;
        keys.waveA = Wave::triangle;
        keys.waveB = Wave::square;
        keys.ratioB = 2.0f;
        keys.mix = 0.23f;
        keys.amp = {0.004f, 0.49f, 0.12f, 0.42f};
        keys.filterEnvelope = {0.003f, 0.22f, 0.08f, 0.4f};
        keys.cutoff = 710.0f;
        keys.filterOctaves = 2.5f;
        keys.resonance = 1.06f;
        keys.delay = 0.24f;
        keys.delaySeconds = 0.36f;
        keys.reverb = 0.25f;

        Patch bell;
        bell.waveA = Wave::sine;
        bell.waveB = Wave::sine;
        bell.ratioB = 1.5f;
        bell.detuneCents = 0.0f;
        bell.mix = 0.17f;
        bell.fm = 0.83f;
        bell.amp = {0.003f, 0.78f, 0.025f, 0.77f};
        bell.cutoff = 1800.0f;
        bell.filterEnvelope = {0.003f, 0.36f, 0.0f, 0.7f};
        bell.filterOctaves = 2.4f;
        bell.delay = 0.27f;
        bell.reverb = 0.43f;

        Patch lead;
        lead.waveA = Wave::pulse;
        lead.waveB = Wave::saw;
        lead.detuneCents = 10.0f;
        lead.mix = 0.29f;
        lead.pulseWidth = 0.22f;
        lead.amp = {0.022f, 0.2f, 0.68f, 0.18f};
        lead.cutoff = 1240.0f;
        lead.resonance = 1.35f;
        lead.filterMode = FilterMode::bandPass;
        lead.filterOctaves = 0.65f;
        lead.vibratoCents = 18.0f;
        lead.lfoHz = 5.3f;
        lead.drive = 0.39f;
        lead.delay = 0.22f;

        Patch air;
        air.waveA = Wave::noise;
        air.waveB = Wave::triangle;
        air.mix = 0.66f;
        air.filterMode = FilterMode::highPass;
        air.cutoff = 320.0f;
        air.filterOctaves = -0.74f;
        air.lfoHz = 0.65f;
        air.lfoFilterOctaves = 1.0f;
        air.amp = {0.17f, 0.46f, 0.34f, 0.71f};
        air.chorus = 0.34f;
        air.reverb = 0.58f;

        return std::array<FactoryPatch, factoryPatchCount> {{
            {"01-acid-bass", "Acid Bass", bass}, {"02-drift-pad", "Drift Pad", pad},
            {"03-glass-keys", "Glass Keys", keys}, {"04-orbit-bells", "Orbit Bells", bell},
            {"05-pulse-lead", "Pulse Lead", lead}, {"06-ion-air", "Ion Air", air}
        }};
    }();
    return patches;
}

} // namespace darwin
