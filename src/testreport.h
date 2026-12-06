#pragma once

#include <QVariantMap>

#include <vector>

#include "textinput.h"

// The charts of keybr's typing test report (ReportScreen.tsx and the widgets
// of keybr-chart), as the data a ChartItem of kind "histogram" or "rolling"
// draws. Speeds are in characters per minute; the view converts to its unit.

// SpeedHistogram: every bar of the distribution of all users' speeds, as
// {value, overlay} scaled as the chart does, with where `speed` lies.
// Keys: bars, min, max (the speeds at the ends), value, beats (the share of
// people the speed is faster than), x (0..1 across the chart, -1 outside),
// y (0..1 up the chart), cdfMin, cdfMax.
QVariantMap speedHistogramChart(double speed);
// AccuracyHistogram: the same over the accuracies 80% to 100%, for `accuracy` in 0..1.
QVariantMap accuracyHistogramChart(double accuracy);
// TimeToTypeHistogram: how many characters took how long, as a speed. Keys:
// bars (as {value}), min, max.
QVariantMap timeToTypeChart(const std::vector<Step> &steps);
// RollingSpeedChart: the speed over the last ten characters. Keys: points
// ([ms, cpm, ...]), bumps (the ms of each typo), xMin, xMax, yMin, yMax and
// average (the test's speed). Empty with fewer than two characters.
QVariantMap rollingSpeedChart(const std::vector<Step> &steps, double averageSpeed);
