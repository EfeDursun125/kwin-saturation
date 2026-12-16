/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <effect/effect.h>
#include <effect/effecthandler.h>

#include <memory>
#include <utility>

namespace KWin
{

class SaturationEffect : public Effect
{
	Q_OBJECT

	// KWin 6.6 returns void from drawWindow(), later versions return bool.
	using DrawWindowResult = decltype(std::declval<Effect &>().drawWindow(
		std::declval<const RenderTarget &>(), std::declval<const RenderViewport &>(),
		std::declval<EffectWindow *>(), int(), std::declval<const Region &>(),
		std::declval<WindowPaintData &>()));

public:
	SaturationEffect();
	~SaturationEffect() override;

	static bool supported();

	void reconfigure(ReconfigureFlags flags) override;
	DrawWindowResult drawWindow(const RenderTarget &renderTarget,
					const RenderViewport &viewport,
					EffectWindow *w,
					int mask,
					const Region &region,
					WindowPaintData &data) override;
	bool isActive() const override;

	int requestedEffectChainPosition() const override
	{
		// runs after the other effects so it acts as a final color-grade pass
		return 99;
	}

private:
	void reloadConfig();

	float m_saturation = 1.25f; // 1.0 = neutral, >1 = more vibrant, <1 = desaturated
};

} // namespace KWin
