/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <KConfigGroup>
#include <algorithm>
#include <cmath>

namespace SaturationSettings
{
inline constexpr char group[] = "Effect-saturationeffect";
inline constexpr char outputs[] = "Outputs";
inline constexpr char saturation[] = "Saturation";
inline constexpr char temperature[] = "Temperature";
inline constexpr char tint[] = "Tint";

inline double readLevel(const KConfigGroup &config, const QString &key, double fallback)
{
	bool ok;
	const double level = config.readEntry(key, QString()).toDouble(&ok);
	return ok && std::isfinite(level) ? std::clamp(level, 0.0, 2.5) : fallback;
}

inline double defaultLevel(const KConfigGroup &config)
{
	return readLevel(config, QLatin1String(saturation), 1.25);
}

inline int readAdjustment(const KConfigGroup &config, const QString &key)
{
	bool ok;
	const int value = config.readEntry(key, QString()).toInt(&ok);
	return ok ? std::clamp(value, -100, 100) : 0;
}
}
