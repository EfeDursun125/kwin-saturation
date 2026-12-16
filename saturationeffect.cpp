/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "saturationeffect.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include <algorithm>
#include <cmath>

namespace KWin
{

SaturationEffect::SaturationEffect()
{
	reloadConfig();
}

SaturationEffect::~SaturationEffect() = default;

bool SaturationEffect::supported()
{
	return effects->isOpenGLCompositing();
}

void SaturationEffect::reconfigure(ReconfigureFlags flags)
{
	Q_UNUSED(flags)
	reloadConfig();
}

void SaturationEffect::reloadConfig()
{
	auto config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
	config->reparseConfiguration();
	KConfigGroup cfg(config, "Effect-saturationeffect");
	const bool enabled = cfg.readEntry("Enabled", true);
	const double saturation = cfg.readEntry("Saturation", 1.25);
	// Same range as the GUI and CLI; ignore hand-edited garbage such as nan or -1.
	m_saturation = !enabled ? 1.0f
		: std::isfinite(saturation) ? static_cast<float>(std::clamp(saturation, 0.0, 2.5)) : 1.25f;
	effects->addRepaintFull();
}

bool SaturationEffect::isActive() const
{
	return !qFuzzyCompare(m_saturation, 1.0f);
}

SaturationEffect::DrawWindowResult SaturationEffect::drawWindow(const RenderTarget &renderTarget,
															  const RenderViewport &viewport,
															  EffectWindow *w,
															  int mask,
															  const Region &region,
															  WindowPaintData &data)
{
	data.multiplySaturation(m_saturation);
	return effects->drawWindow(renderTarget, viewport, w, mask, region, data);
}

} // namespace KWin
