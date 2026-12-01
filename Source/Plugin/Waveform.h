#pragma once

#include "Genome.h"

#include <algorithm>
#include <cmath>

namespace darwin {

using Waveform = std::array<std::array<float, 2>, 80>;

inline Waveform summariseWaveform(const StereoRender& audio)
{
    Waveform result {};
    const auto samples = std::min(audio[0].size(), audio[1].size());
    float peak = 0;
    for (std::size_t bin = 0; bin < result.size(); ++bin) {
        for (std::size_t i = bin * samples / result.size(); i < (bin + 1) * samples / result.size(); ++i) {
            for (const auto& channel : audio) {
                const float value = channel[i];
                if (!std::isfinite(value)) continue;
                result[bin][0] = std::min(result[bin][0], value);
                result[bin][1] = std::max(result[bin][1], value);
                peak = std::max(peak, std::abs(value));
            }
        }
    }
    const float displayGain = 1.0f / std::max(peak, .025f);
    for (auto& bin : result) for (auto& value : bin) value *= displayGain;
    return result;
}

} // namespace darwin
