#pragma once

#include <cstdint>
#include <utility>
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

    // The stream's position, `mark` and `reset` of `RNGStream` in types.ts.
    int32_t mark() const { return m_x; }
    void reset(int32_t mark) { m_x = mark; }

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

// `randomSamples`: `size` distinct elements of the list, in a partial
// Fisher-Yates shuffle that draws one number per element, as sample.ts does.
template <typename T>
std::vector<T> randomSamples(const std::vector<T> &list, size_t size, Rng &random) {
    const size_t length = list.size();
    std::vector<T> shuffled = list;
    if (size > length)
        return shuffled; // Upstream throws.
    for (size_t i = 0; i < size; ++i) {
        const size_t j = static_cast<size_t>(jsToInt32(static_cast<double>(i) + random() * static_cast<double>(length - i)));
        std::swap(shuffled[i], shuffled[j]);
    }
    shuffled.resize(size);
    return shuffled;
}
