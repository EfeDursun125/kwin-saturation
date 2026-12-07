/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <algorithm>
#include <cmath>

// Shared by the KWin effect and the GUI. The kwin-saturation shell helper
// repeats these values; keep them in sync.
namespace SaturationLimits
{
constexpr double defaultValue = 1.25;
constexpr double minimum = 0.0;
constexpr double maximum = 2.5;

inline double sanitize(double value)
{
	return std::isfinite(value) ? std::clamp(value, minimum, maximum) : defaultValue;
}
}
