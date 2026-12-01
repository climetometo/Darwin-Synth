#include "Genome.h"
#include "Synth.h"

#include <algorithm>
#include <cmath>

namespace darwin {

StereoRender renderAudition(const Genome& genome, int sampleRate)
{
    struct Event { int tick, note; float velocity; };
    constexpr Event events[] {
        {0, 48, .82f}, {3, 55, .68f}, {6, 60, .75f}, {9, 64, .64f},
        {42, 64, 0}, {49, 60, 0}, {54, 55, 0}, {58, 48, 0},
        {62, 67, .8f}, {75, 67, 0}, {80, 62, .70f}, {102, 62, 0},
        {111, 45, .76f}, {112, 52, .68f}, {114, 60, .61f},
        {184, 45, 0}, {184, 52, 0}, {184, 60, 0}
    };
    const int rate = std::clamp(sampleRate, 8000, 192000);
    const int length = 3 * rate;
    StereoRender audio {std::vector<float>(length), std::vector<float>(length)};
    Synth synth;
    synth.setPatch(genome.toPatch());
    synth.prepare(rate);
    int offset = 0;
    for (const auto& event : events) {
        const int sample = event.tick * rate / 100;
        synth.render(audio[0].data() + offset, audio[1].data() + offset, sample - offset);
        if (event.velocity > 0) synth.noteOn(0, event.note, event.velocity);
        else synth.noteOff(0, event.note);
        offset = sample;
    }
    synth.render(audio[0].data() + offset, audio[1].data() + offset, length - offset);
    // A short fade makes even unusually long releases safe to stop at the preview boundary.
    const int fade = rate / 20;
    for (int i = 0; i < fade; ++i)
        for (auto& channel : audio)
            channel[length - fade + i] *= static_cast<float>(fade - i - 1) / static_cast<float>(fade);
    return audio;
}

Fingerprint analyseAudition(const StereoRender& audio, int sampleRate) noexcept
{
    Fingerprint result;
    const auto length = std::min(audio[0].size(), audio[1].size());
    if (sampleRate <= 0 || length == 0) return result;
    std::array<double, 4> bands {};
    std::array<double, 8> times {};
    std::array<float, 3> low {};
    std::array<float, 3> pole {};
    constexpr float frequency[] {160, 730, 3100};
    for (std::size_t i = 0; i < pole.size(); ++i)
        pole[i] = 1.0f - std::exp(-6.2831853f * frequency[i] / static_cast<float>(sampleRate));
    double windowEnergy = 0.0, gatedEnergy = 0.0, leftEnergy = 0.0, rightEnergy = 0.0, cross = 0.0;
    std::size_t gatedSamples = 0, busy = 0, windowSamples = 0;
    const std::size_t window = static_cast<std::size_t>(std::max(1, sampleRate / 20));
    for (std::size_t i = 0; i < length; ++i) {
        const float left = audio[0][i], right = audio[1][i];
        if (!std::isfinite(left) || !std::isfinite(right)) {
            result.finite = false;
            return result;
        }
        const auto peak = std::max(std::abs(left), std::abs(right));
        result.peak = std::max(result.peak, peak);
        if (peak > .92f) ++busy;
        leftEnergy += left * left;
        rightEnergy += right * right;
        cross += left * right;
        const float mid = (left + right) * .5f;
        for (std::size_t j = 0; j < low.size(); ++j) low[j] += pole[j] * (mid - low[j]);
        const float split[] {low[0], low[1] - low[0], low[2] - low[1], mid - low[2]};
        for (std::size_t j = 0; j < bands.size(); ++j) bands[j] += split[j] * split[j];
        const float energy = (left * left + right * right) * .5f;
        times[i * times.size() / length] += energy;
        windowEnergy += energy;
        ++windowSamples;
        if (windowSamples == window || i + 1 == length) {
            if (windowEnergy > 0.0001 * static_cast<double>(windowSamples)) {
                gatedEnergy += windowEnergy;
                gatedSamples += windowSamples;
            }
            windowEnergy = 0;
            windowSamples = 0;
        }
    }
    if (gatedSamples > 0) result.rms = static_cast<float>(std::sqrt(gatedEnergy / static_cast<double>(gatedSamples)));
    result.nearCeiling = static_cast<float>(busy) / static_cast<float>(length);
    result.correlation = static_cast<float>(cross / std::sqrt(leftEnergy * rightEnergy + 1.0e-18));
    const double total = leftEnergy + rightEnergy + 1.0e-12;
    for (std::size_t j = 0; j < bands.size(); ++j)
        result.shape[j] = static_cast<float>(std::sqrt(bands[j] * 2.0 / total));
    for (std::size_t j = 0; j < times.size(); ++j)
        result.shape[j + 4] = .55f * static_cast<float>(std::sqrt(times[j] * 2.0 / total));
    result.shape[12] = .18f * (1.0f - result.correlation);
    result.shape[13] = .13f * std::clamp(result.peak / (result.rms + .0001f) / 6.0f, 0.0f, 1.0f);
    result.shape[14] = .16f * static_cast<float>(gatedSamples) / static_cast<float>(length);
    return result;
}

bool Fingerprint::playable() const noexcept
{
    return finite && rms >= .025f && rms <= .55f && peak >= .035f && peak <= .981f && nearCeiling < .04f
        && correlation > -.25f;
}

float Fingerprint::auditionGain() const noexcept
{
    if (!finite || rms <= 0.0f || peak <= 0.0f) return 0.0f;
    return std::min({.10f / rms, .85f / peak, 3.0f});
}

float Fingerprint::distance(const Fingerprint& other) const noexcept
{
    float sum = 0.0f;
    for (std::size_t i = 0; i < shape.size(); ++i) {
        const float diff = shape[i] - other.shape[i];
        sum += diff * diff;
    }
    return std::sqrt(sum);
}

} // namespace darwin
