#pragma once
// Deterministic random numbers for the world simulation.
// PCG32 (O'Neill): the same seed gives the same sequence on MSVC, clang and gcc.
// std::uniform_*_distribution is NOT used anywhere: its output differs between
// standard libraries, which would make a UE (MSVC) world diverge from a test (gcc) world.
#include <cstdint>
#include <vector>

namespace morpheus {

class Rng {
public:
    explicit Rng(uint64_t seed = 1, uint64_t stream = 0xda3e39cb94b95bdbULL) { Seed(seed, stream); }

    void Seed(uint64_t seed, uint64_t stream = 0xda3e39cb94b95bdbULL) {
        state_ = 0;
        inc_ = (stream << 1u) | 1u;
        Next();
        state_ += seed;
        Next();
    }

    uint32_t Next() {
        const uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const uint32_t xorshifted = uint32_t(((old >> 18u) ^ old) >> 27u);
        const uint32_t rot = uint32_t(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
    }

    /** Uniform integer in [0, bound). */
    uint32_t Bounded(uint32_t bound) {
        if (bound <= 1) return 0;
        const uint32_t threshold = (~bound + 1u) % bound;
        for (;;) {
            const uint32_t r = Next();
            if (r >= threshold) return r % bound;
        }
    }

    /** Uniform in [0, 1), 24-bit resolution (exact in float and double). */
    double Unit() { return double(Next() >> 8) * (1.0 / 16777216.0); }
    double Uniform(double lo, double hi) { return lo + (hi - lo) * Unit(); }
    /** Uniform integer in [lo, hi], inclusive. */
    int Range(int lo, int hi) { return hi <= lo ? lo : lo + int(Bounded(uint32_t(hi - lo) + 1u)); }
    bool Chance(double p) { return Unit() < p; }

    template <class T> const T& Pick(const std::vector<T>& v) { return v[Bounded(uint32_t(v.size()))]; }

    uint64_t State() const { return state_; }

private:
    uint64_t state_ = 0;
    uint64_t inc_ = 1;
};

} // namespace morpheus
