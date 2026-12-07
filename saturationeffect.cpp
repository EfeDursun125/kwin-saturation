/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "saturationeffect.h"

#include <KConfigGroup>
#include <KSharedConfig>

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
	const KConfigGroup cfg(config, QStringLiteral("Effect-saturationeffect"));
	const bool enabled = cfg.readEntry(QStringLiteral("Enabled"), true);
	// kwinrc can be edited by hand; keep the value within the range the GUI and CLI accept.
	const double saturation = SaturationLimits::sanitize(
		cfg.readEntry(QStringLiteral("Saturation"), SaturationLimits::defaultValue));
	m_saturation = enabled ? static_cast<float>(saturation) : 1.0f;
	effects->addRepaintFull();
}

bool SaturationEffect::isActive() const
{
	return !qFuzzyCompare(m_saturation, 1.0f);
}

#if KWIN_SATURATION_DRAWWINDOW_RETURNS_BOOL
bool
#else
void
#endif
SaturationEffect::drawWindow(const RenderTarget &renderTarget,
							 const RenderViewport &viewport,
							 EffectWindow *w,
							 int mask,
							 const KWIN_SATURATION_REGION_TYPE &region,
							 WindowPaintData &data)
{
	data.multiplySaturation(m_saturation);
	return effects->drawWindow(renderTarget, viewport, w, mask, region, data);
}

} // namespace KWin
