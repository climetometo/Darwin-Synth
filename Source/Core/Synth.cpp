#include "Synth.h"

#include <algorithm>
#include <cmath>

namespace darwin {
namespace {

constexpr float pi = 3.14159265358979323846f;
constexpr float tau = 2.0f * pi;
constexpr float voiceGain = 0.30f;
constexpr auto smoothedFields = std::array {
    &Patch::ratioA, &Patch::ratioB, &Patch::detuneCents, &Patch::mix, &Patch::pulseWidth,
    &Patch::fm, &Patch::cutoff, &Patch::resonance, &Patch::filterOctaves, &Patch::lfoHz,
    &Patch::vibratoCents, &Patch::lfoFilterOctaves, &Patch::drive, &Patch::chorus,
    &Patch::delay, &Patch::delaySeconds, &Patch::feedback, &Patch::reverb, &Patch::gain
};

float wrap(float phase) noexcept { return phase - std::floor(phase); }
float sine(float phase) noexcept { return std::sin(tau * phase); }
float flushTiny(float x) noexcept { return std::abs(x) < 1.0e-18f ? 0.0f : x; }

std::uint32_t randomBits(std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

float polyBlep(float phase, float step) noexcept
{
    if (phase < step) {
        const float x = phase / step - 1.0f;
        return -x * x;
    }
    if (phase > 1.0f - step) {
        const float x = (phase - 1.0f) / step + 1.0f;
        return x * x;
    }
    return 0.0f;
}

float polyBlamp(float phase, float step) noexcept
{
    const float distance = std::min(phase, 1.0f - phase);
    if (distance >= step) return 0.0f;
    const float x = 1.0f - distance / step;
    return step * x * x * x / 3.0f;
}

float oscillator(Wave wave, float phase, float increment, float width, std::uint32_t& noise) noexcept
{
    if (wave == Wave::noise)
        return static_cast<float>(randomBits(noise) >> 8) * (1.0f / 8388608.0f) - 1.0f;

    const float step = std::min(increment, 0.45f);
    float sample = 0.0f;
    switch (wave) {
        case Wave::sine: sample = sine(phase); break;
        case Wave::triangle:
            sample = 1.0f - 4.0f * std::abs(phase - 0.5f)
                     + 4.0f * (polyBlamp(phase, step) - polyBlamp(wrap(phase + 0.5f), step));
            break;
        case Wave::saw: sample = 2.0f * phase - 1.0f - polyBlep(phase, step); break;
        case Wave::square: width = 0.5f; [[fallthrough]];
        case Wave::pulse:
            sample = (phase < width ? 2.0f : 0.0f) - 2.0f * width
                     + polyBlep(phase, step) - polyBlep(wrap(phase - width), step);
            break;
        case Wave::noise: break;
    }
    return sample * std::clamp((0.45f - increment) / 0.09f, 0.0f, 1.0f);
}

float protect(float sample) noexcept
{
    const float magnitude = std::abs(sample);
    constexpr float knee = 0.82f, room = 0.16f;
    if (magnitude <= knee) return sample;
    const float excess = magnitude - knee;
    return std::copysign(knee + room * excess / (excess + room), sample);
}

} // namespace

void Synth::Envelope::start(EnvelopeSettings e, float rate) noexcept
{
    settings = e;
    level = 0.0f;
    step = 1.0f / (settings.attack * rate);
    stage = Stage::attack;
}

void Synth::Envelope::stop(float rate) noexcept
{
    if (stage == Stage::off || stage == Stage::release) return;
    step = level / (settings.release * rate);
    stage = Stage::release;
}

float Synth::Envelope::tick(float rate) noexcept
{
    switch (stage) {
        case Stage::attack:
            level += step;
            if (level >= 1.0f) {
                level = 1.0f;
                step = (1.0f - settings.sustain) / (settings.decay * rate);
                stage = Stage::decay;
            }
            break;
        case Stage::decay:
            level -= step;
            if (level <= settings.sustain) {
                level = settings.sustain;
                stage = Stage::sustain;
            }
            break;
        case Stage::release:
            level -= step;
            if (level <= 1.0e-9f) {
                level = 0.0f;
                stage = Stage::off;
            }
            break;
        case Stage::off:
        case Stage::sustain: break;
    }
    return level;
}

void Synth::Filter::tune(float cutoff, float q, float rate) noexcept
{
    const float g = std::tan(pi * std::clamp(cutoff, 20.0f, 0.42f * rate) / rate);
    damping = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + damping));
    a2 = g * a1;
    a3 = g * a2;
}

float Synth::Filter::tick(float input, const ModeFade<3>& mode) noexcept
{
    const float v3 = input - state2;
    const float band = a1 * state1 + a2 * v3;
    const float low = state2 + a2 * state1 + a3 * v3;
    state1 = flushTiny(2.0f * band - state1);
    state2 = flushTiny(2.0f * low - state2);
    if (mode.remaining == 0) {
        if (mode.target == static_cast<std::size_t>(FilterMode::highPass)) return input - damping * band - low;
        if (mode.target == static_cast<std::size_t>(FilterMode::bandPass)) return band;
        return low;
    }
    return mode.weights[0] * low + mode.weights[1] * (input - damping * band - low) + mode.weights[2] * band;
}

void Synth::DelayLine::prepare(std::size_t samples)
{
    buffer.assign(samples, 0.0f);
    cursor = 0;
}

void Synth::DelayLine::clear() noexcept
{
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    cursor = 0;
}

float Synth::DelayLine::read(float samples) const noexcept
{
    const auto size = buffer.size();
    const auto whole = static_cast<std::size_t>(samples);
    const auto nearer = cursor >= whole ? cursor - whole : cursor + size - whole;
    const auto farther = nearer == 0 ? size - 1 : nearer - 1;
    return buffer[nearer] + (samples - static_cast<float>(whole)) * (buffer[farther] - buffer[nearer]);
}

void Synth::DelayLine::push(float value) noexcept
{
    buffer[cursor] = flushTiny(value);
    if (++cursor == buffer.size()) cursor = 0;
}

void Synth::Effects::prepare(float rate)
{
    for (auto& line : chorus) line.prepare(static_cast<std::size_t>(0.026f * rate) + 2);
    for (auto& line : echo) line.prepare(static_cast<std::size_t>(0.86f * rate) + 2);
    constexpr std::array seconds {0.0297f, 0.0371f, 0.0411f, 0.0531f};
    for (std::size_t i = 0; i < room.size(); ++i) {
        roomTaps[i] = std::round(seconds[i] * rate);
        room[i].prepare(static_cast<std::size_t>(roomTaps[i]) + 2);
    }
}

void Synth::Effects::reset() noexcept
{
    for (auto& line : chorus) line.clear();
    for (auto& line : echo) line.clear();
    for (auto& line : room) line.clear();
    damped.fill(0.0f);
    chorusPhase = 0.0f;
}

std::array<float, 2> Synth::Effects::tick(float input, const Patch& p, float rate) noexcept
{
    // Rational soft saturation, with a parallel blend to retain low-level dynamics.
    const float saturated = 2.6f * input / (1.0f + std::abs(2.6f * input));
    input += p.drive * (saturated - input);

    const float modulation = 0.0042f * sine(chorusPhase);
    chorusPhase = wrap(chorusPhase + 0.32f / rate);
    float left = input + p.chorus * (0.8f * chorus[0].read(rate * (0.014f + modulation)) - 0.3f * input);
    float right = input + p.chorus * (0.8f * chorus[1].read(rate * (0.018f - modulation)) - 0.3f * input);
    for (auto& line : chorus) line.push(input);

    const float echoLeft = echo[0].read(rate * p.delaySeconds);
    const float echoRight = echo[1].read(rate * p.delaySeconds * 0.77f);
    echo[0].push(left + p.feedback * echoRight);
    echo[1].push(right + p.feedback * echoLeft);
    left += p.delay * echoLeft;
    right += p.delay * echoRight;

    // A four-delay feedback network. The normalized Hadamard matrix is energy preserving.
    for (std::size_t i = 0; i < room.size(); ++i)
        damped[i] = flushTiny(damped[i] + 0.36f * (room[i].read(roomTaps[i]) - damped[i]));
    const auto [a, b, c, d] = damped;
    const float direct = 0.30f * (left + right);
    constexpr float feedback = 0.405f; // 0.5 matrix normalization times 0.81 loop gain.
    room[0].push(direct + feedback * (a + b + c + d));
    room[1].push(-direct + feedback * (a - b + c - d));
    room[2].push(direct + feedback * (a + b - c - d));
    room[3].push(-direct + feedback * (a - b - c + d));
    return {left + p.reverb * (a + b - c + d) * 0.5f,
            right + p.reverb * (a - b - c - d) * 0.5f};
}

void Synth::prepare(double sampleRate, std::uint32_t seed)
{
    rate_ = static_cast<float>(std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 192000.0) : 48000.0);
    discreteFadeSamples_ = static_cast<int>(rate_ * .008f);
    seed_ = seed == 0 ? defaultSeed : seed;
    smoothing_ = 1.0f - std::exp(-1.0f / (0.012f * rate_));
    stealDecay_ = std::exp(-1.0f / (0.0015f * rate_));
    effects_.prepare(rate_);
    reset();
    prepared_ = true;
}

void Synth::reset() noexcept
{
    voices_ = {};
    channels_ = {};
    pitchFactors_.fill(1.0f);
    current_ = target_;
    waveA_.reset(static_cast<std::size_t>(target_.waveA));
    waveB_.reset(static_cast<std::size_t>(target_.waveB));
    filterMode_.reset(static_cast<std::size_t>(target_.filterMode));
    effects_.reset();
    rng_ = seed_;
    age_ = 0;
    lfoPhase_ = 0.0f;
    filterClock_ = 0;
}

void Synth::setPatch(Patch patch) noexcept
{
    target_ = validated(patch);
    waveA_.select(static_cast<std::size_t>(target_.waveA), discreteFadeSamples_);
    waveB_.select(static_cast<std::size_t>(target_.waveB), discreteFadeSamples_);
    filterMode_.select(static_cast<std::size_t>(target_.filterMode), discreteFadeSamples_);
}

void Synth::noteOn(int channel, int note, float velocity) noexcept
{
    if (!prepared_ || channel < 0 || channel >= 16 || note < 0 || note > 127 || !std::isfinite(velocity)) return;
    if (velocity <= 0.0f) {
        noteOff(channel, note);
        return;
    }
    const auto rank = [](const Voice& voice) {
        if (!voice.active()) return 0;
        return voice.amp.stage == Envelope::Stage::release ? 1 : 2;
    };
    auto* voice = &*std::min_element(voices_.begin(), voices_.end(), [&](const Voice& a, const Voice& b) {
        const int left = rank(a), right = rank(b);
        return left != right ? left < right : a.age < b.age;
    });
    const float previous = voice->last;
    *voice = {};
    voice->fade = previous;
    voice->age = ++age_;
    voice->noise = randomBits(rng_);
    voice->channel = channel;
    voice->note = note;
    voice->keyDown = true;
    voice->frequency = 440.0f * std::exp2(static_cast<float>(note - 69) / 12.0f);
    voice->velocity = std::sqrt(std::min(velocity, 1.0f));
    voice->amp.start(target_.amp, rate_);
    voice->tone.start(target_.filterEnvelope, rate_);
    voice->filter.tune(current_.cutoff, current_.resonance, rate_);
}

void Synth::release(Voice& voice) noexcept
{
    voice.amp.stop(rate_);
    voice.tone.stop(rate_);
}

void Synth::noteOff(int channel, int note) noexcept
{
    Voice* oldest = nullptr;
    for (auto& voice : voices_) {
        if (voice.active() && voice.keyDown && voice.channel == channel && voice.note == note
            && (oldest == nullptr || voice.age < oldest->age)) oldest = &voice;
    }
    if (oldest != nullptr) {
        oldest->keyDown = false;
        if (!channels_[channel].sustain) release(*oldest);
    }
}

void Synth::pitchWheel(int channel, int value) noexcept
{
    if (channel < 0 || channel >= 16) return;
    const int offset = std::clamp(value, 0, 16383) - 8192;
    channels_[channel].target = (2.0f / 12.0f) * static_cast<float>(offset) / (offset > 0 ? 8191.0f : 8192.0f);
}

void Synth::controlChange(int channel, int controller, int value) noexcept
{
    if (channel < 0 || channel >= 16) return;
    if (controller != 64 && controller != 120 && controller != 121 && controller != 123) return;
    auto& state = channels_[channel];
    if (controller == 64) state.sustain = value >= 64;
    if (controller == 121) {
        state.sustain = false;
        state.target = 0.0f;
    }
    for (auto& voice : voices_) {
        if (!voice.active() || voice.channel != channel) continue;
        if (controller == 120) voice = {};
        if (controller == 123) voice.keyDown = false;
        if (!voice.keyDown && !state.sustain) release(voice);
    }
}

float Synth::blendOscillator(const ModeFade<6>& mode, float phase, float increment, std::uint32_t& noise) const noexcept
{
    if (mode.remaining == 0)
        return oscillator(static_cast<Wave>(mode.target), phase, increment, current_.pulseWidth, noise);
    float output = 0;
    for (std::size_t i = 0; i < mode.weights.size(); ++i)
        if (mode.weights[i] > 0) output += mode.weights[i] * oscillator(static_cast<Wave>(i), phase, increment,
                                                                        current_.pulseWidth, noise);
    return output;
}

float Synth::voiceSample(Voice& v, float vibrato, float lfo, float detune, bool tune) noexcept
{
    const float envelope = v.amp.tick(rate_);
    const float filterEnvelope = v.tone.tick(rate_);
    const float base = v.frequency * pitchFactors_[v.channel] * vibrato / rate_;
    const float incrementB = base * current_.ratioB * detune;
    const float fm = current_.fm > 0.0f
        ? sine(v.phaseB) * current_.fm * std::clamp((0.45f - incrementB) / 0.09f, 0.0f, 1.0f) : 0.0f;
    const float incrementA = base * current_.ratioA * (1.0f + fm);
    const float a = blendOscillator(waveA_, v.phaseA, incrementA, v.noise);
    const float b = blendOscillator(waveB_, v.phaseB, incrementB, v.noise);
    v.phaseA = wrap(v.phaseA + incrementA);
    v.phaseB = wrap(v.phaseB + incrementB);

    if (tune) {
        const float octaves = current_.filterOctaves * filterEnvelope + current_.lfoFilterOctaves * lfo;
        v.filter.tune(current_.cutoff * std::exp2(octaves), current_.resonance, rate_);
    }
    const float dry = a + current_.mix * (b - a);
    v.last = v.filter.tick(dry, filterMode_) * envelope * v.velocity * voiceGain + v.fade;
    v.fade = flushTiny(v.fade * stealDecay_);
    return v.last;
}

void Synth::render(float* left, float* right, int samples) noexcept
{
    if (left == nullptr || samples <= 0) return;
    if (!prepared_) {
        std::fill_n(left, samples, 0.0f);
        if (right != nullptr) std::fill_n(right, samples, 0.0f);
        return;
    }
    for (int i = 0; i < samples; ++i) {
        for (auto field : smoothedFields)
            current_.*field += smoothing_ * (target_.*field - current_.*field);
        for (std::size_t ch = 0; ch < channels_.size(); ++ch) {
            auto& channel = channels_[ch];
            if (channel.bend != channel.target) {
                channel.bend += smoothing_ * (channel.target - channel.bend);
                if (std::abs(channel.bend - channel.target) < 1.0e-6f) channel.bend = channel.target;
                pitchFactors_[ch] = std::exp2(channel.bend);
            }
        }
        const float lfo = sine(lfoPhase_);
        lfoPhase_ = wrap(lfoPhase_ + current_.lfoHz / rate_);
        const float vibrato = std::exp2(current_.vibratoCents * lfo / 1200.0f);
        const float detune = std::exp2(current_.detuneCents / 1200.0f);
        waveA_.advance(discreteFadeSamples_);
        waveB_.advance(discreteFadeSamples_);
        filterMode_.advance(discreteFadeSamples_);
        float mono = 0.0f;
        for (auto& voice : voices_) {
            if (voice.active()) mono += voiceSample(voice, vibrato, lfo, detune, filterClock_ == 0);
        }
        filterClock_ = (filterClock_ + 1) & 7;
        const auto stereo = effects_.tick(mono, current_, rate_);
        const float l = protect(stereo[0] * current_.gain);
        const float r = protect(stereo[1] * current_.gain);
        left[i] = right != nullptr ? l : (l + r) * 0.5f;
        if (right != nullptr) right[i] = r;
    }
}

int Synth::activeVoices() const noexcept
{
    return static_cast<int>(std::count_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.active(); }));
}

} // namespace darwin
