#pragma once

#include "Genome.h"

#include <algorithm>
#include <atomic>

namespace darwin {

class PatchChannel {
public:
    PatchChannel() { publish(Genome::fromPatch(factoryPatches()[0].patch)); }

    // The processor serialises publishers on its control side.
    void publish(const Genome& genome) noexcept
    {
        version_.fetch_add(1);
        for (std::size_t i = 0; i < geneCount; ++i) genes_[i].store(genome.values[i]);
        version_.fetch_add(1);
    }

    bool read(Genome& destination, unsigned& observed) const noexcept
    {
        const auto start = version_.load();
        if ((start & 1U) != 0 || start == observed) return false;
        Genome snapshot;
        for (std::size_t i = 0; i < geneCount; ++i) snapshot.values[i] = genes_[i].load();
        if (start != version_.load()) return false;
        destination = snapshot;
        observed = start;
        return true;
    }

private:
    static_assert(std::atomic<float>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free);
    std::array<std::atomic<float>, geneCount> genes_ {};
    std::atomic<unsigned> version_ {0};
};

class PreviewPlayer {
public:
    static constexpr int rate = 48000;

    unsigned begin() noexcept { return ticket_.fetch_add(1, std::memory_order_acq_rel) + 1; }
    bool wanted(unsigned ticket) const noexcept { return ticket_.load(std::memory_order_acquire) == ticket; }

    // A single background worker owns publication. Vectors are moved and reclaimed there.
    void publish(unsigned ticket, StereoRender render) noexcept
    {
        const float gain = analyseAudition(render, rate).auditionGain();
        if (gain <= 0 || !wanted(ticket)) return;
        for (auto& slot : slots_) {
            auto state = slot.state.load(std::memory_order_acquire);
            if (state != free && state != ready) continue;
            if (!slot.state.compare_exchange_strong(state, writing, std::memory_order_acq_rel)) continue;
            slot.samples = std::move(render);
            slot.gain = gain;
            slot.ticket = ticket;
            slot.state.store(ready, std::memory_order_release);
            return;
        }
    }

    // The audio side owns positions and a playing slot until publishing it as free.
    void prepare(double sampleRate) noexcept
    {
        increment_ = rate / std::clamp(sampleRate, 8000.0, 192000.0);
        release();
    }

    void mix(float* left, float* right, int length) noexcept
    {
        const auto requested = ticket_.load(std::memory_order_acquire);
        if (playing_ < 0) claim(requested);
        for (int i = 0; i < length && playing_ >= 0; ++i) {
            auto& slot = slots_[playing_];
            const auto index = static_cast<std::size_t>(position_);
            if (index + 1 >= slot.samples[0].size()) {
                release();
                break;
            }
            const auto fraction = static_cast<float>(position_ - static_cast<double>(index));
            const auto gain = slot.gain * lastGain_;
            const auto sample = [&](int ch) {
                const auto& values = slot.samples[ch];
                return (values[index] + fraction * (values[index + 1] - values[index])) * gain;
            };
            const float l = sample(0), r = sample(1);
            left[i] = limit(left[i] + (right != nullptr ? l : (l + r) * .5f));
            if (right != nullptr) right[i] = limit(right[i] + r);
            position_ += increment_;
            if (requested != slot.ticket) {
                lastGain_ -= .015625f;
                if (lastGain_ <= 0) {
                    release();
                    claim(requested);
                }
            }
        }
    }

private:
    enum State : unsigned { free, writing, ready, playing };
    struct Slot {
        std::atomic<unsigned> state {free};
        unsigned ticket = 0;
        float gain = 0;
        StereoRender samples;
    };

    static float limit(float value) noexcept
    {
        if (value > .85f) return .85f + .13f * (value - .85f) / (value - .72f);
        if (value < -.85f) return -.85f + .13f * (value + .85f) / (-.72f - value);
        return value;
    }

    void release() noexcept
    {
        if (playing_ >= 0) slots_[playing_].state.store(free, std::memory_order_release);
        playing_ = -1;
        position_ = 0;
        lastGain_ = 1;
    }

    void claim(unsigned requested) noexcept
    {
        for (int i = 0; i < static_cast<int>(slots_.size()); ++i) {
            auto& slot = slots_[i];
            unsigned expected = ready;
            if (!slot.state.compare_exchange_strong(expected, playing, std::memory_order_acq_rel)) continue;
            if (slot.ticket == requested) {
                playing_ = i;
                return;
            }
            slot.state.store(free, std::memory_order_release);
        }
    }

    std::array<Slot, 3> slots_;
    std::atomic<unsigned> ticket_ {0};
    int playing_ = -1;
    double position_ = 0, increment_ = 1;
    float lastGain_ = 1.0f;
};

} // namespace darwin
