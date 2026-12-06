#pragma once

#include <cstdint>
#include <vector>

// Ports of keybr's random number generators (packages/keybr-rand). They
// reproduce JavaScript's number semantics bit for bit, so a seed gives the
// same lessons here as on keybr.com, and tests can compare with upstream.
class Rng {
public:
    virtual ~Rng() = default;
    // A number in [0, 1).
    virtual double operator()() = 0;
};

// keybr's linear congruential generator, `LCG` in rng/lcg.ts. Lessons use it.
class Lcg final : public Rng {
public:
    explicit Lcg(double seed);
    double operator()() override;

private:
    int32_t m_x;
};

// `XorShift128Plus` in rng/xorshift128plus.ts.
class XorShift128Plus final : public Rng {
public:
    explicit XorShift128Plus(double seed);
    double operator()() override;

private:
    uint32_t m_s0lo, m_s0hi, m_s1lo, m_s1hi;
};

// JavaScript's ToInt32, which `|`, `&`, `^` and `<<` apply to their operands.
int32_t jsToInt32(double value);

// `randomSample`: one element of a non-empty list, uniformly.
template <typename T>
const T &randomSample(const std::vector<T> &list, Rng &random) {
    return list[static_cast<size_t>(jsToInt32(random() * static_cast<double>(list.size())))];
}

// `weightedRandomSample`: one element of a non-empty list, by weight.
template <typename T, typename Weight>
const T &weightedRandomSample(const std::vector<T> &list, Weight weight, Rng &random) {
    double sum = 0;
    for (const T &v : list)
        sum += weight(v);
    double r = random() * sum;
    for (const T &v : list) {
        const double w = weight(v);
        if (r <= w)
            return v;
        r -= w;
    }
    return list.back(); // Unreachable with finite weights; upstream throws.
}
