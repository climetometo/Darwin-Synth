#include "Synth.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
thread_local bool trackAllocations = false;
thread_local std::size_t allocations = 0;
}

void* operator new(std::size_t size)
{
    if (trackAllocations) ++allocations;
    if (void* pointer = std::malloc(std::max(size, std::size_t {1}))) return pointer;
    throw std::bad_alloc {};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {
using darwin::Patch;
using darwin::Synth;
using darwin::Wave;
using Samples = std::vector<float>;

void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

double rms(const Samples& samples)
{
    double power = 0.0;
    for (float sample : samples) power += sample * sample;
    return std::sqrt(power / static_cast<double>(samples.size()));
}

void checkOutput(const Samples& samples)
{
    for (float value : samples) require(std::isfinite(value) && std::abs(value) <= 0.98001f, "invalid output sample");
}

Patch cleanPatch(Wave wave = Wave::sine)
{
    Patch p;
    p.waveA = wave;
    p.mix = 0.0f;
    p.cutoff = 16000.0f;
    p.filterOctaves = 0.0f;
    p.amp = {0.005f, 0.01f, 1.0f, 0.05f};
    p.drive = 0.0f;
    return p;
}

Samples renderTone(Patch p, int note, float velocity, int block, bool bend = false, std::uint32_t seed = 42)
{
    Synth synth;
    synth.setPatch(p);
    synth.prepare(48000, seed);
    synth.noteOn(0, note, velocity);
    if (bend) synth.pitchWheel(0, 16383);
    Samples audio(28800);
    for (int offset = 0; offset < static_cast<int>(audio.size()); offset += block)
        synth.render(audio.data() + offset, nullptr, std::min(block, static_cast<int>(audio.size()) - offset));
    return audio;
}

double frequency(const Samples& audio)
{
    int edges = 0;
    for (std::size_t i = 4801; i < audio.size(); ++i)
        if (audio[i - 1] <= 0.0f && audio[i] > 0.0f) ++edges;
    return 48000.0 * edges / static_cast<double>(audio.size() - 4800);
}

double amplitudeAt(const Samples& audio, double hz)
{
    double real = 0.0, imag = 0.0;
    const double phaseStep = 6.283185307179586 * hz / 48000.0;
    for (std::size_t i = 4800; i < audio.size(); ++i) {
        const double phase = phaseStep * static_cast<double>(i);
        real += audio[i] * std::cos(phase);
        imag += audio[i] * std::sin(phase);
    }
    return 2.0 * std::hypot(real, imag) / static_cast<double>(audio.size() - 4800);
}

void signal()
{
    const auto sine = renderTone(cleanPatch(), 69, 1.0f, 256);
    const auto quiet = renderTone(cleanPatch(), 69, 0.25f, 256);
    const auto bent = renderTone(cleanPatch(), 69, 1.0f, 256, true);
    require(std::abs(frequency(sine) - 440.0) <= 2.0, "A4 tuning");
    require(std::abs(frequency(bent) - 493.88) <= 2.0, "two semitone pitch bend");
    require(std::abs(rms(quiet) / rms(sine) - 0.5) < 0.01, "velocity response");
    for (const auto wave : {Wave::sine, Wave::triangle, Wave::saw, Wave::square, Wave::pulse, Wave::noise}) {
        const auto audio = renderTone(cleanPatch(wave), 69, 1.0f, 63);
        require(rms(audio) > 0.035, "silent oscillator");
        checkOutput(audio);
    }
    const auto highSaw = renderTone(cleanPatch(Wave::saw), 117, 1.0f, 64);
    const double aliasRatio = amplitudeAt(highSaw, 19840.0) / amplitudeAt(highSaw, 7040.0);
    require(aliasRatio < 0.12, "PolyBLEP should suppress the folded fourth harmonic below -18 dBc");
    std::cout << "High saw folded fourth harmonic " << 20.0 * std::log10(aliasRatio) << " dBc\n";

    for (const auto& preset : darwin::factoryPatches()) {
        Synth synth;
        synth.setPatch(preset.patch);
        synth.prepare(44100);
        Samples left(44100), right(44100);
        synth.noteOn(0, 48, 0.84f);
        synth.noteOn(0, 64, 0.61f);
        synth.render(left.data(), right.data(), static_cast<int>(left.size()));
        checkOutput(left);
        checkOutput(right);
        require(rms(left) > 0.012 && rms(right) > 0.012, "silent factory patch");
        if (preset.patch.chorus > 0.0f) require(left != right, "stereo chorus collapsed");
    }
}

void midi()
{
    Synth synth;
    synth.setPatch(cleanPatch());
    synth.prepare(48000);
    Samples audio(4800);
    synth.render(audio.data(), nullptr, 4800);
    require(rms(audio) == 0.0, "initial silence");
    synth.noteOn(-1, 64, 1.0f);
    synth.noteOn(16, 64, 1.0f);
    synth.noteOn(0, 128, 1.0f);
    synth.noteOn(0, 64, std::numeric_limits<float>::quiet_NaN());
    require(synth.activeVoices() == 0, "invalid MIDI input");
    synth.noteOn(0, 60, 1.0f);
    synth.noteOn(0, 60, 0.8f);
    synth.noteOn(1, 60, 1.0f);
    synth.render(audio.data(), nullptr, 4800);
    synth.noteOn(0, 60, 0.0f);
    synth.render(audio.data(), nullptr, 4800);
    require(synth.activeVoices() == 2, "repeated note and MIDI channels");
    synth.controlChange(0, 64, 127);
    synth.noteOff(0, 60);
    synth.render(audio.data(), nullptr, 4800);
    require(synth.activeVoices() == 2, "sustain pedal should hold released note");
    synth.controlChange(0, 64, 0);
    synth.render(audio.data(), nullptr, 4800);
    require(synth.activeVoices() == 1, "sustain pedal up should release note");
    synth.controlChange(1, 120, 0);
    require(synth.activeVoices() == 0, "all sound off should clear voices");
    for (int note = 45; note < 45 + Synth::polyphony + 5; ++note) synth.noteOn(0, note, 0.9f);
    require(synth.activeVoices() == Synth::polyphony, "voice stealing exceeded limit");
    synth.render(audio.data(), nullptr, 4800);
    synth.controlChange(0, 123, 0);
    synth.render(audio.data(), nullptr, 4800);
    require(synth.activeVoices() == 0, "all notes off should finish releases");
}

void stability()
{
    Patch p;
    p.waveA = static_cast<Wave>(99);
    p.cutoff = std::numeric_limits<float>::infinity();
    p.amp.release = std::numeric_limits<float>::quiet_NaN();
    p.fm = 999.0f;
    p.mix = -1.0f;
    const auto clean = darwin::validated(p);
    require(clean.waveA == Patch().waveA && clean.cutoff == Patch().cutoff
        && clean.amp.release == Patch().amp.release && clean.fm == 0.85f && clean.mix == 0.0f, "patch sanitation");
    p = cleanPatch(Wave::noise);
    require(renderTone(p, 69, 0.7f, 1) == renderTone(p, 69, 0.7f, 1024), "block size changed seeded render");
    require(renderTone(p, 69, 0.7f, 127, false, 41) != renderTone(p, 69, 0.7f, 127, false, 42), "noise seed ignored");

    p.waveB = Wave::pulse;
    p.ratioA = 8.0f;
    p.ratioB = 0.25f;
    p.fm = 0.85f;
    p.pulseWidth = 0.08f;
    p.mix = 0.5f;
    p.cutoff = 20000.0f;
    p.resonance = 7.0f;
    p.chorus = p.delay = p.feedback = p.reverb = p.drive = p.gain = 1.0f;
    p.filterOctaves = 5.0f;
    p.lfoFilterOctaves = 3.0f;
    p.lfoHz = 18.0f;
    for (const int rate : {8000, 44100, 48000, 96000, 192000}) {
        Synth synth;
        synth.setPatch(p);
        synth.prepare(rate);
        for (int n = 0; n < Synth::polyphony; ++n) synth.noteOn(n, n * 8, 1.0f);
        Samples left(1024), right(1024);
        for (int i = 0; i < 96; ++i) {
            constexpr int blocks[] {1, 16, 63, 127, 512, 1024};
            p.filterMode = static_cast<darwin::FilterMode>(i % 3);
            p.cutoff = i % 2 == 0 ? 25.0f : 20000.0f;
            p.delaySeconds = i % 2 == 0 ? 0.06f : 0.85f;
            synth.setPatch(p);
            synth.pitchWheel(i % 16, i % 2 == 0 ? 0 : 16383);
            synth.render(left.data(), right.data(), blocks[i % 6]);
            checkOutput(left);
            checkOutput(right);
        }
    }
}

void stress()
{
    constexpr int block = 127;
    std::array<float, block> left {}, right {};
    double largestSwitch = 0;
    std::int64_t total = 0;
    for (const int rate : {44100, 48000, 96000, 192000}) {
        Synth synth, reference;
        auto patch = cleanPatch(Wave::sine);
        patch.cutoff = 210;
        patch.resonance = 2.5f;
        synth.setPatch(patch);
        reference.setPatch(patch);
        synth.prepare(rate);
        reference.prepare(rate);
        synth.noteOn(0, 48, 1);
        reference.noteOn(0, 48, 1);
        for (int i = 0; i < 48; ++i) {
            synth.render(left.data(), nullptr, block);
            reference.render(right.data(), nullptr, block);
        }
        patch.waveA = Wave::square;
        patch.filterMode = darwin::FilterMode::highPass;
        synth.setPatch(patch);
        synth.render(left.data(), nullptr, block);
        reference.render(right.data(), nullptr, block);
        const auto switchStep = std::abs(left.front() - right.front());
        largestSwitch = std::max(largestSwitch, static_cast<double>(switchStep));
        require(switchStep < .006f, "oscillator and filter automation caused an abrupt sample jump");

        patch = darwin::factoryPatches()[1].patch;
        patch.drive = .61f;
        patch.delay = .62f;
        patch.feedback = .66f;
        patch.fm = .36f;
        synth.setPatch(patch);
        for (int i = 0; i < Synth::polyphony; ++i) synth.noteOn(i, 39 + i * 2, .92f);
        bool valid = true;
        allocations = 0;
        trackAllocations = true;
        for (int i = 0; i < rate * 18 / block; ++i) {
            if (i % 11 == 0) {
                patch.waveA = static_cast<Wave>(i % 6);
                patch.waveB = static_cast<Wave>((i + 1) % 6);
                patch.filterMode = static_cast<darwin::FilterMode>(i % 3);
                patch.cutoff = 180.f + float(i % 170) * 70.f;
                synth.setPatch(patch);
            }
            const int channel = i % Synth::polyphony;
            if (i % 27 == 0) {
                synth.noteOff(channel, 39 + channel * 2);
                synth.noteOn(channel, 39 + channel * 2, .88f);
                synth.pitchWheel(channel, (i * 17) % 16384);
            }
            synth.render(left.data(), right.data(), block);
            for (int j = 0; j < block; ++j)
                if (!std::isfinite(left[j]) || !std::isfinite(right[j])
                    || std::abs(left[j]) > .9801f || std::abs(right[j]) > .9801f) valid = false;
            total += block;
        }
        trackAllocations = false;
        require(valid, "multi-rate soak exceeded output bounds");
        require(allocations == 0, "heap allocation while automating the synth");
    }
    std::cout << "72 seconds of 16-voice automation, " << total
              << " stereo frames, largest first-sample switch deviation " << largestSwitch << '\n';
}

void realtime()
{
    using Clock = std::chrono::steady_clock;
    constexpr int rate = 48000, block = 128, runs = 1600;
    constexpr double budgetMs = 1000.0 * block / rate;
    Synth synth;
    auto patch = darwin::factoryPatches()[1].patch;
    patch.fm = 0.4f;
    patch.delay = 0.35f;
    synth.setPatch(patch);
    synth.prepare(rate);
    std::array<float, block> left {}, right {};
    for (int n = 0; n < Synth::polyphony; ++n) synth.noteOn(n, n + 50, 0.95f);
    for (int i = 0; i < 100; ++i) synth.render(left.data(), right.data(), block);
    std::array<double, runs> timings {};
    allocations = 0;
    trackAllocations = true;
    for (int i = 0; i < runs; ++i) {
        const auto start = Clock::now();
        if (i % 16 == 0) {
            const int note = i / 16 % Synth::polyphony;
            synth.noteOff(note, 50 + note);
            synth.noteOn(note, 50 + note, 0.8f);
            synth.pitchWheel(note, 8192 + i);
            patch.cutoff = 800.0f + static_cast<float>(i);
            synth.setPatch(patch);
        }
        synth.render(left.data(), right.data(), block);
        timings[i] = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
    trackAllocations = false;
    std::sort(timings.begin(), timings.end());
    const double p95 = timings[static_cast<std::size_t>(runs * 0.95) - 1];
    std::cout << "16 voices at 48 kHz / 128 samples: median " << timings[runs / 2] << " ms, p95 "
              << p95 << " ms, max " << timings.back() << " ms, block budget " << budgetMs
              << " ms, C++ allocations " << allocations << '\n';
    require(allocations == 0, "allocation in render loop");
#ifdef NDEBUG
    require(p95 < budgetMs, "95th percentile exceeds realtime deadline");
#endif
}
} // namespace

int main(int argc, char** argv)
{
    const std::string_view test = argc == 2 ? argv[1] : "";
    try {
        if (test == "signal") signal();
        else if (test == "midi") midi();
        else if (test == "stability") stability();
        else if (test == "realtime") realtime();
        else if (test == "stress") stress();
        else return 2;
        std::cout << test << " passed\n";
    } catch (const std::exception& error) {
        std::cerr << test << ": " << error.what() << '\n';
        return 1;
    }
}
