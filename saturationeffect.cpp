/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "saturationeffect.h"
#include "saturation_settings.h"

#include <core/output.h>
#include <KSharedConfig>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <algorithm>

namespace KWin
{

SaturationEffect::SaturationEffect()
{
	connect(effects, &EffectsHandler::screenAdded, this, &SaturationEffect::updateActiveOutputs);
	connect(effects, &EffectsHandler::screenRemoved, this, &SaturationEffect::updateActiveOutputs);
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
	const KConfigGroup cfg(config, SaturationSettings::group);
	m_outputLevels.clear();
	m_defaultLevel = 1.0f;
	if (cfg.readEntry("Enabled", true))
	{
		m_defaultLevel = SaturationSettings::defaultLevel(cfg);
		const KConfigGroup outputs = cfg.group(SaturationSettings::outputs);
		for (const QString &name : outputs.keyList())
			m_outputLevels.insert(name, SaturationSettings::readLevel(outputs, name, m_defaultLevel));
	}
	m_paintLevel = m_defaultLevel;
	updateActiveOutputs();
}

void SaturationEffect::updateActiveOutputs()
{
	const auto screens = effects->screens();
	m_active = std::any_of(screens.cbegin(), screens.cend(), [this](LogicalOutput *screen)
	{
		return !qFuzzyCompare(m_outputLevels.value(screen->name(), m_defaultLevel), 1.0f);
	});
	effects->addRepaintFull();
}

bool SaturationEffect::isActive() const
{
	return m_active;
}

SaturationEffect::PaintResult SaturationEffect::paintScreen(const RenderTarget &renderTarget,
		const RenderViewport &viewport, int mask, const Region &region, LogicalOutput *screen)
{
	// Each output's paint pass gets its own saturation level.
	const QScopedValueRollback<float> pass(m_paintLevel,
		screen ? m_outputLevels.value(screen->name(), m_defaultLevel) : m_defaultLevel);
	return effects->paintScreen(renderTarget, viewport, mask, region, screen);
}

SaturationEffect::PaintResult SaturationEffect::paintWindow(const RenderTarget &renderTarget,
		const RenderViewport &viewport, EffectWindow *w, int mask, const Region &region, WindowPaintData &data)
{
	// Keep the output-dependent adjustment out of other effects' cached window textures.
	// Restore it afterwards: Slide reuses one data object for every screen.
	const qreal previous = data.saturation();
	const auto restore = qScopeGuard([&data, previous]() { data.setSaturation(previous); });
	data.multiplySaturation(m_paintLevel);
	return effects->paintWindow(renderTarget, viewport, w, mask, region, data);
}

} // namespace KWin
