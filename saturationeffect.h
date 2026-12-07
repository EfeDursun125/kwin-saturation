/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <effect/effect.h>
#include <effect/effecthandler.h>

#include "saturation_limits.h"

#include <memory>

namespace KWin
{

class SaturationEffect : public Effect
{
	Q_OBJECT

public:
	SaturationEffect();
	~SaturationEffect() override;

	static bool supported();

	void reconfigure(ReconfigureFlags flags) override;
	// The drawWindow() signature changed in KWin 6.6 (Region instead of
	// QRegion) and 6.8 (bool return value); CMake selects the right one.
#if KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL
	bool
#else
	void
#endif
	drawWindow(const RenderTarget &renderTarget,
			   const RenderViewport &viewport,
			   EffectWindow *w,
			   int mask,
			   const KWIN_SATURATION_REGION_TYPE &region,
			   WindowPaintData &data) override;
	bool isActive() const override;

	int requestedEffectChainPosition() const override
	{
		// runs after the other effects so it acts as a final color-grade pass
		return 99;
	}

private:
	void reloadConfig();

	float m_saturation = static_cast<float>(SaturationLimits::defaultValue); // 1.0 = neutral, >1 = more vibrant, <1 = desaturated
};

} // namespace KWin
