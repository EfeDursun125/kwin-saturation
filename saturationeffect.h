/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <effect/effect.h>
#include <effect/effecthandler.h>

#include <QHash>
#include <utility>

namespace KWin
{

class SaturationEffect : public Effect
{
	Q_OBJECT

	// KWin 6.6 paint methods return void, later versions return bool.
	using PaintResult = decltype(std::declval<Effect &>().drawWindow(
		std::declval<const RenderTarget &>(), std::declval<const RenderViewport &>(),
		std::declval<EffectWindow *>(), int(), std::declval<const Region &>(),
		std::declval<WindowPaintData &>()));

public:
	SaturationEffect();
	~SaturationEffect() override;

	static bool supported();

	void reconfigure(ReconfigureFlags flags) override;
	PaintResult paintScreen(const RenderTarget &renderTarget, const RenderViewport &viewport,
					int mask, const Region &region, LogicalOutput *screen) override;
	PaintResult drawWindow(const RenderTarget &renderTarget,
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
	void updateActiveOutputs();

	QHash<QString, float> m_outputLevels;
	float m_defaultLevel = 1.25f;
	float m_paintLevel = 1.25f;
	bool m_active = false;
};

} // namespace KWin
