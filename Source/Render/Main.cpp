#include "Synth.h"
#include "EvolutionRender.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {

constexpr int sampleRate = 48000;

struct Event { int sample, note; float velocity; };

struct Score {
    std::vector<Event> events;
    void note(double start, double duration, int pitch, float velocity)
    {
        events.push_back({static_cast<int>(std::lround(start * sampleRate)), pitch, velocity});
        events.push_back({static_cast<int>(std::lround((start + duration) * sampleRate)), pitch, 0.0f});
    }
};

Score makeScore(int index)
{
    Score s;
    if (index == 0) {
        constexpr int pitches[] {36, 36, 48, 36, 43, 36, 46, 43, 36, 36, 48, 51, 43, 41, 39, 34};
        for (int i = 0; i < 32; ++i) {
            const double swing = i % 2 == 0 ? 0.0 : 0.025;
            s.note(0.12 + i * 0.205 + swing, i % 4 == 0 ? 0.17 : 0.11,
                   pitches[i % 16], i % 4 == 0 ? 0.95f : 0.65f);
        }
    } else if (index == 1 || index == 5) {
        constexpr int chords[][4] {{45, 57, 60, 64}, {41, 57, 60, 65}, {48, 55, 60, 64}, {43, 55, 59, 62}};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                s.note(0.10 + i * 1.85 + j * 0.035, 1.55, chords[i][j] + (index == 5 ? 12 : 0), 0.64f);
    } else if (index == 2) {
        constexpr int chords[][4] {{48, 55, 59, 64}, {45, 52, 55, 60}, {41, 48, 52, 57}, {43, 50, 53, 59}};
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 4; ++j)
                s.note(0.1 + i * 1.67 + j * 0.068, 0.86, chords[i][j], j == 0 ? 0.80f : 0.64f);
            s.note(0.98 + i * 1.67, 0.26, chords[i][3] + 12, 0.66f);
        }
    } else if (index == 3) {
        constexpr int melody[] {72, 79, 81, 83, 76, 74, 77, 84, 79, 81, 76, 72};
        for (int i = 0; i < 12; ++i) {
            const double at = 0.12 + i * 0.54;
            s.note(at, 0.44, melody[i], i % 3 == 0 ? 0.85f : 0.58f);
            if (i % 3 == 0) s.note(at + 0.12, 0.49, melody[i] - 12, 0.53f);
        }
    } else {
        constexpr int melody[] {69, 72, 76, 74, 72, 67, 69, 64, 69, 72, 76, 79, 77, 76, 72, 69};
        for (int i = 0; i < 16; ++i)
            s.note(0.1 + i * 0.42, i % 4 == 3 ? 0.35 : 0.25, melody[i], i % 4 == 0 ? 0.88f : 0.66f);
    }
    std::stable_sort(s.events.begin(), s.events.end(), [](const Event& a, const Event& b) {
        if (a.sample != b.sample) return a.sample < b.sample;
        return a.velocity < b.velocity; // Release existing notes before retriggering.
    });
    return s;
}

struct Levels { float peak = 0.0f, rms = 0.0f; };

Levels levels(const juce::AudioBuffer<float>& audio)
{
    Levels result;
    double energy = 0.0;
    int counted = 0;
    constexpr int window = sampleRate / 10;
    for (int start = 0; start < audio.getNumSamples(); start += window) {
        const int count = std::min(window, audio.getNumSamples() - start);
        const float left = audio.getRMSLevel(0, start, count);
        const float right = audio.getRMSLevel(1, start, count);
        const double power = (left * left + right * right) * 0.5;
        if (power >= 0.0001) { // Exclude silence and tails quieter than -40 dBFS RMS.
            energy += power * count;
            counted += count;
        }
    }
    result.peak = audio.getMagnitude(0, audio.getNumSamples());
    if (counted > 0) result.rms = static_cast<float>(std::sqrt(energy / counted));
    return result;
}

juce::AudioBuffer<float> render(int index)
{
    const auto score = makeScore(index);
    constexpr double tails[] {0.65, 2.65, 2.2, 2.5, 1.65, 2.5};
    const int total = score.events.back().sample + static_cast<int>(tails[index] * sampleRate);
    juce::AudioBuffer<float> audio(2, total);
    darwin::Synth synth;
    synth.setPatch(darwin::factoryPatches()[index].patch);
    synth.prepare(sampleRate);
    int cursor = 0;
    for (const auto& event : score.events) {
        synth.render(audio.getWritePointer(0, cursor), audio.getWritePointer(1, cursor), event.sample - cursor);
        if (event.velocity > 0.0f) synth.noteOn(0, event.note, event.velocity);
        else synth.noteOff(0, event.note);
        cursor = event.sample;
    }
    synth.render(audio.getWritePointer(0, cursor), audio.getWritePointer(1, cursor), total - cursor);
    audio.applyGainRamp(total - 2400, 2400, 1.0f, 0.0f);
    const auto meter = levels(audio);
    if (meter.rms > 0.0f && meter.peak > 0.0f)
        audio.applyGain(std::min({0.10f / meter.rms, 0.89f / meter.peak, 3.0f}));
    return audio;
}

bool writeWav(const juce::File& file, const juce::AudioBuffer<float>& audio)
{
    juce::TemporaryFile temporary(file);
    std::unique_ptr<juce::OutputStream> stream = temporary.getFile().createOutputStream();
    if (stream == nullptr) return false;
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions().withSampleRate(sampleRate)
        .withChannelLayout(juce::AudioChannelSet::stereo()).withBitsPerSample(24);
    auto writer = wav.createWriterFor(stream, options);
    if (writer == nullptr || !writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples())) return false;
    if (!writer->flush()) return false;
    writer.reset();
    return temporary.overwriteTargetFileWithTemporary();
}

bool verifyWav(const juce::File& file, const juce::AudioBuffer<float>& reference)
{
    juce::WavAudioFormat wav;
    auto stream = file.createInputStream();
    if (!stream) return false;
    const std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(), true));
    if (!reader || reader->sampleRate != sampleRate || reader->numChannels != 2 || reader->bitsPerSample != 24
        || reader->lengthInSamples != reference.getNumSamples() || reader->usesFloatingPointData) return false;
    juce::AudioBuffer<float> decoded(2, reference.getNumSamples());
    if (!reader->read(&decoded, 0, decoded.getNumSamples(), 0, true, true)) return false;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < decoded.getNumSamples(); ++i)
            if (!std::isfinite(decoded.getSample(ch, i))
                || std::abs(decoded.getSample(ch, i) - reference.getSample(ch, i)) > 2.0e-7f) return false;
    const auto meter = levels(decoded);
    return meter.peak > 0.02f && meter.peak <= 0.891f && meter.rms > 0.025f;
}

} // namespace

int main(int argc, char** argv)
{
    const std::string_view command = argc > 1 ? argv[1] : "";
    if (argc == 2 && command == "--self-test-genome") {
        if (verifyDnaFormat()) return 0;
        std::cerr << "DNA format round-trip or rejection check failed\n";
        return 1;
    }
    const auto& patches = darwin::factoryPatches();
    if (argc == 2 && command == "--list") {
        for (const auto& patch : patches) std::cout << patch.id << "  " << patch.name << '\n';
        return 0;
    }
    const bool selfTest = command == "--self-test";
    const bool evolution = command == "--population";
    const bool dna = command == "--factory-dna";
    const bool all = command == "--all" || selfTest;
    const auto found = std::find_if(patches.begin(), patches.end(), [command](const auto& patch) { return patch.id == command; });
    if (argc != 3 || (!all && !evolution && !dna && found == patches.end())) {
        std::cerr << "Usage: DarwinRender --list | --all <directory> | --population <directory> | --factory-dna <directory> | <patch-id> <directory>\n";
        return 2;
    }
    const auto directory = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2]));
    const auto status = directory.createDirectory();
    if (status.failed()) {
        std::cerr << status.getErrorMessage() << '\n';
        return 1;
    }
    if (dna) {
        for (const auto& factory : patches) {
            const auto genome = darwin::Genome::fromPatch(factory.patch);
            const auto json = darwin::genomeJson(genome);
            const auto file = directory.getChildFile(juce::String(factory.id.data()) + ".json");
            if (!file.replaceWithText(json)) return 1;
            const auto restored = darwin::readGenomeJson(file.loadFileAsString());
            if (!restored || !(*restored == genome)) return 1;
        }
        return 0;
    }
    if (evolution) {
        constexpr std::uint64_t seed = 0xDA471A21;
        const auto root = darwin::initialise(seed);
        const auto next = darwin::breed(root, 0x25, seed + 1, {});
        if (!next) return 1;
        for (int generation = 0; generation < 2; ++generation) {
            const auto& population = generation == 0 ? root : *next;
            for (int i = 0; i < darwin::Population::size; ++i) {
                const auto& candidate = population.candidates[i];
                const auto samples = darwin::renderAudition(candidate.genome, sampleRate);
                const auto meter = darwin::analyseAudition(samples, sampleRate);
                juce::AudioBuffer<float> audio(2, static_cast<int>(samples[0].size()));
                for (int ch = 0; ch < 2; ++ch)
                    audio.copyFrom(ch, 0, samples[ch].data(), audio.getNumSamples(), meter.auditionGain());
                const auto id = "g" + juce::String(generation) + "-" + juce::String(i + 1);
                const auto wave = directory.getChildFile(id + ".wav");
                if (!writeWav(wave, audio) || !verifyWav(wave, audio)
                    || !directory.getChildFile(id + ".json").replaceWithText(darwin::genomeJson(candidate.genome)))
                    return 1;
            }
        }
        return 0;
    }
    for (int i = 0; i < darwin::factoryPatchCount; ++i) {
        if (!all && &patches[i] != &*found) continue;
        const auto audio = render(i);
        const auto file = directory.getChildFile(juce::String(patches[i].id.data()) + ".wav");
        if (!writeWav(file, audio) || (selfTest && !verifyWav(file, audio))) {
            std::cerr << "WAV write or verification failed for " << file.getFullPathName() << '\n';
            return 1;
        }
        const auto meter = levels(audio);
        std::cout << std::fixed << std::setprecision(2) << patches[i].id << " | "
                  << static_cast<double>(audio.getNumSamples()) / sampleRate << " s | peak "
                  << juce::Decibels::gainToDecibels(meter.peak) << " dBFS | gated RMS "
                  << juce::Decibels::gainToDecibels(meter.rms) << " dBFS\n";
    }
}
