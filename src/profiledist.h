#pragma once

#include <vector>

// The counts behind keybr's "Relative Typing Speed" and "Relative Accuracy"
// histograms, before smoothing: 751 speeds (0 to 750 characters per minute)
// and 1001 accuracies (0 to 100% in steps of 0.1%).
std::vector<double> rawSpeedCounts();
std::vector<double> rawAccuracyCounts();
