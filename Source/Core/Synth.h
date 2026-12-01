#pragma once

#include "Patch.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace darwin {

class Synth {
public:
    static constexpr int polyphony = 16;
    static constexpr std::uint32_t defaultSeed = 0xDA471A21u;

    // Prepare off the audio thread. This clears voices and allocates effect buffers.
    void prepare(double sampleRate, std::uint32_t seed = defaultSeed);

    // All methods below belong to the same render thread after preparation.
    void reset() noexcept;
    void setPatch(Patch patch) noexcept;
    void noteOn(int channel, int note, float velocity) noexcept;
    void noteOff(int channel, int note) noexcept;
    void pitchWheel(int channel, int value) noexcept;
    void controlChange(int channel, int controller, int value) noexcept;
    // Replaces the destination samples. Right can be null for a mono downmix.
    void render(float* left, float* right, int samples) noexcept;
    int activeVoices() const noexcept;

private:
    struct Envelope {
        enum class Stage { off, attack, decay, sustain, release };
        Stage stage = Stage::off;
        EnvelopeSettings settings;
        float level = 0.0f, step = 0.0f;
        void start(EnvelopeSettings e, float rate) noexcept;
        void stop(float rate) noexcept;
        float tick(float rate) noexcept;
    };

    struct Filter {
        float state1 = 0.0f, state2 = 0.0f;
        float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, damping = 1.0f;
        void tune(float cutoff, float q, float rate) noexcept;
        float tick(float input, FilterMode mode) noexcept;
    };

    struct Voice {
        Envelope amp, tone;
        Filter filter;
        std::uint64_t age = 0;
        std::uint32_t noise = 1;
        int channel = 0, note = 0;
        bool keyDown = false;
        float frequency = 0.0f, velocity = 0.0f;
        float phaseA = 0.0f, phaseB = 0.0f;
        float last = 0.0f, fade = 0.0f;
        bool active() const noexcept { return amp.stage != Envelope::Stage::off; }
    };

    struct DelayLine {
        std::vector<float> buffer;
        std::size_t cursor = 0;
        void prepare(std::size_t samples);
        void clear() noexcept;
        float read(float samples) const noexcept;
        void push(float value) noexcept;
    };

    struct Effects {
        std::array<DelayLine, 2> chorus, echo;
        std::array<DelayLine, 4> room;
        std::array<float, 4> roomTaps {}, damped {};
        float chorusPhase = 0.0f;
        void prepare(float rate);
        void reset() noexcept;
        std::array<float, 2> tick(float input, const Patch& p, float rate) noexcept;
    };

    struct Channel {
        float bend = 0.0f, target = 0.0f;
        bool sustain = false;
    };

    float voiceSample(Voice& voice, float vibrato, float lfo, bool tune) noexcept;
    void release(Voice& voice) noexcept;

    Patch target_, current_;
    Effects effects_;
    std::array<Voice, polyphony> voices_ {};
    std::array<Channel, 16> channels_ {};
    std::array<float, 16> pitchFactors_ {};
    std::uint32_t seed_ = defaultSeed, rng_ = defaultSeed;
    std::uint64_t age_ = 0;
    float rate_ = 48000.0f, lfoPhase_ = 0.0f;
    float smoothing_ = 0.0f, stealDecay_ = 0.0f;
    int filterClock_ = 0;
    bool prepared_ = false;
};

} // namespace darwin
