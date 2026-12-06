#pragma once

#include <cstddef>
#include <vector>

// The counts behind keybr's "Relative Typing Speed" and "Relative Accuracy"
// histograms, before smoothing: 751 speeds (0 to 750 characters per minute)
// and 1001 accuracies (0 to 100% in steps of 0.1%).
std::vector<double> rawSpeedCounts();
std::vector<double> rawAccuracyCounts();

// `Distribution` in keybr-math/lib/dist.ts: the probability and cumulative
// distribution of a histogram of counts.
class Distribution {
public:
    explicit Distribution(const std::vector<double> &samples);
    int length() const { return static_cast<int>(m_pmf.size()); }
    // Zero outside the histogram.
    double pmf(int i) const { return i < 0 || i >= length() ? 0 : m_pmf[static_cast<size_t>(i)]; }
    // The share at or below `index`, rounded: 0 below the histogram, 1 above.
    double cdf(double index) const;
    // A value in 0..1 to a histogram index, and back.
    int scale(double value) const;
    double unscale(int index) const { return static_cast<double>(index) / (length() - 1); }
    const std::vector<double> &pmfs() const { return m_pmf; }
    const std::vector<double> &cdfs() const { return m_cdf; }

private:
    std::vector<double> m_pmf, m_cdf;
};

// `smooth` and `bucketize` of keybr-chart/lib/dist/util.ts: a moving average
// of 2 * wnd + 1 values, and runs of values that each take their mean.
std::vector<double> smooth(const std::vector<double> &data, int wnd);
std::vector<double> bucketize(const std::vector<double> &data, int buckets);

// `makeSpeedDistribution` and `makeAccuracyDistribution` of
// keybr-chart/lib/dist/dist.ts.
Distribution speedDistribution();
Distribution accuracyDistribution();
