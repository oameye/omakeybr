#include "testreport.h"

#include <QVariantList>

#include <algorithm>
#include <cmath>

#include "profiledist.h"
#include "result.h"

namespace {

// `Range` in keybr-math/lib/range.ts.
struct Range {
    double min = NAN, max = NAN;
    static Range from(const std::vector<double> &values) {
        Range r;
        for (double v : values) {
            r.min = std::isnan(r.min) ? v : std::min(r.min, v);
            r.max = std::isnan(r.max) ? v : std::max(r.max, v);
        }
        return r;
    }
    double normalize(double v) const { return max == min ? min : (v - min) / (max - min); }
};

// The bars from index `from` to `to`, {value, overlay} normalized as the
// histograms do: by the range of the whole distribution's pmf and cdf.
QVariantMap histogramChart(const Distribution &dist, int from, int to) {
    const Range rPmf = Range::from(dist.pmfs()), rCdf = Range::from(dist.cdfs());
    QVariantList bars;
    for (int i = from; i <= to; ++i)
        bars << QVariantMap{{"value", rPmf.normalize(dist.pmfs()[static_cast<size_t>(i)])},
                            {"overlay", rCdf.normalize(dist.cdfs()[static_cast<size_t>(i)])}};
    return {{"bars", bars}, {"cdfMin", rCdf.min}, {"cdfMax", rCdf.max}};
}

} // namespace

QVariantMap speedHistogramChart(double speed) {
    const Distribution dist = speedDistribution();
    const int last = dist.length() - 1;
    QVariantMap out = histogramChart(dist, 0, last);
    const Range rCdf{out["cdfMin"].toDouble(), out["cdfMax"].toDouble()};
    const double beats = dist.cdf(speed);
    const bool inside = speed >= 0 && speed <= last;
    out["min"] = 0.0;
    out["max"] = static_cast<double>(last);
    out["value"] = speed;
    out["beats"] = beats;
    out["x"] = inside ? speed / last : -1.0;
    out["y"] = rCdf.normalize(beats);
    return out;
}

QVariantMap accuracyHistogramChart(double accuracy) {
    const Distribution dist = accuracyDistribution();
    // Only the top fifth, 80% to 100%.
    const int from = dist.scale(0.8), to = dist.scale(1.0);
    QVariantMap out = histogramChart(dist, from, to);
    const Range rCdf{out["cdfMin"].toDouble(), out["cdfMax"].toDouble()};
    const int index = dist.scale(accuracy);
    const double beats = dist.cdf(index);
    const bool inside = index >= from && index <= to;
    out["min"] = static_cast<double>(from) / (dist.length() - 1);
    out["max"] = static_cast<double>(to) / (dist.length() - 1);
    out["value"] = accuracy;
    out["beats"] = beats;
    out["x"] = inside ? static_cast<double>(index - from) / (to - from) : -1.0;
    out["y"] = rCdf.normalize(beats);
    return out;
}

QVariantMap timeToTypeChart(const std::vector<Step> &steps) {
    std::vector<double> histogram(1501, 0);
    for (const Step &step : steps) {
        if (step.timeToType > 0) {
            const auto index = static_cast<long>(std::lround(timeToSpeed(step.timeToType)));
            if (index >= 0 && index < static_cast<long>(histogram.size()))
                histogram[static_cast<size_t>(index)] += 1;
        }
    }
    histogram = bucketize(histogram, 15);
    const Range range = Range::from(histogram);
    QVariantList bars;
    for (double v : histogram)
        bars << QVariantMap{{"value", range.normalize(v)}};
    return {{"bars", bars}, {"min", 0.0}, {"max", static_cast<double>(histogram.size() - 1)}};
}

QVariantMap rollingSpeedChart(const std::vector<Step> &steps, double averageSpeed) {
    if (steps.size() < 2)
        return {};
    QVariantList points, bumps;
    double xMin = NAN, xMax = NAN, yMin = NAN, yMax = NAN;
    for (size_t i = 1; i < steps.size(); ++i) {
        const size_t delta = std::min<size_t>(10, i);
        const double dt = steps[i].timeStamp - steps[i - delta].timeStamp;
        const double speed = dt > 0 ? static_cast<double>(delta) / (dt / 1000) * 60 : 0;
        const double t = steps[i].timeStamp - steps.front().timeStamp;
        points << t << speed;
        if (steps[i].typo)
            bumps << t;
        xMin = std::isnan(xMin) ? t : std::min(xMin, t);
        xMax = std::isnan(xMax) ? t : std::max(xMax, t);
        yMin = std::isnan(yMin) ? speed : std::min(yMin, speed);
        yMax = std::isnan(yMax) ? speed : std::max(yMax, speed);
    }
    return {{"points", points}, {"bumps", bumps}, {"xMin", xMin}, {"xMax", xMax},
            {"yMin", yMin},     {"yMax", yMax},   {"average", averageSpeed}};
}
