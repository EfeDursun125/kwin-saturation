/*
	SPDX-FileCopyrightText: 2026 EfeDursun125

	SPDX-License-Identifier: GPL-3.0-or-later
*/

#include "saturationeffect.h"
#include "saturation_settings.h"

#include <core/output.h>
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <opengl/eglcontext.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/glvertexbuffer.h>
#include <KSharedConfig>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <algorithm>
#include <cmath>
#include <span>
#include <type_traits>

namespace KWin
{

namespace
{
const QVector3D neutralGains{1.0f, 1.0f, 1.0f};

QVector3D channelGains(int temperature, int tint)
{
	// Adjust red/blue and green/magenta independently in linear light.
	const float t = temperature / 200.0f;
	const float g = tint / 400.0f;
	const QVector3D gains{std::exp2(-t + g), std::exp2(-2.0f * g), std::exp2(t + g)};
	return gains / std::max({gains.x(), gains.y(), gains.z()});
}

void applyWhiteBalance(const RenderTarget &target, const RenderViewport &viewport,
		const Region &region, const QVector3D &gains)
{
	if (region.isEmpty() || !target.framebuffer() || !EglContext::currentContext())
		return;

	const Region damage = viewport.transform().map(region & viewport.deviceRect() & target.transformedRect(), target.transformedSize());
	if (damage.isEmpty())
		return;

	auto *shader = ShaderManager::instance()->shader(ShaderTrait::UniformColor);
	if (!shader)
		return;

	auto *vbo = GLVertexBuffer::streamingBuffer();
	const auto vertices = vbo->map<QVector2D>(damage.rects().size() * 6);
	if (!vertices)
		return;
	auto vertex = vertices->begin();
	for (const Rect &rect : damage.rects())
	{
		const float left = rect.x(), top = rect.y();
		const float right = left + rect.width(), bottom = top + rect.height();
		*vertex++ = {left, top};
		*vertex++ = {left, bottom};
		*vertex++ = {right, top};
		*vertex++ = {right, top};
		*vertex++ = {left, bottom};
		*vertex++ = {right, bottom};
	}
	vbo->unmap();
	static constexpr GLVertexAttrib position{VA_Position, 2, GL_FLOAT, 0};
	vbo->setAttribLayout(std::span(&position, 1), sizeof(QVector2D));
	vbo->setVertexCount(vertices->size());

	// shortcut: nonlinear encodings approximate gains away from reference white, use a color-managed pass for calibrated HDR.
	const auto &color = target.colorDescription();
	const auto transfer = color->transferFunction();
	const float reference = color->referenceLuminance();
	// KWin 6.6 and 6.7 lack whiteNitsToEncoded().
	const float white = transfer.nitsToEncoded(QVector3D(reference, reference, reference)).x();
	const QVector3D encoded = white > 0.0f
		? transfer.nitsToEncoded(gains * reference) / white : gains;

	const ShaderBinder binder(shader);
	QMatrix4x4 projection;
	projection.ortho(0, target.size().width(), target.size().height(), 0, -1, 1);
	shader->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, projection);
	shader->setUniform(GLShader::ColorUniform::Color, QVector4D(encoded, 1.0f));

	// Preserve the compositor's GL state and multiply only freshly painted pixels.
	const GLboolean blend = glIsEnabled(GL_BLEND);
	const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
	GLint srcRgb, dstRgb, srcAlpha, dstAlpha, equationRgb, equationAlpha;
	glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
	glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
	glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
	glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
	glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
	glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);
	glEnable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glBlendEquation(GL_FUNC_ADD);
	glBlendFuncSeparate(GL_ZERO, GL_SRC_COLOR, GL_ZERO, GL_ONE);

	vbo->render(GL_TRIANGLES);

	glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
	glBlendEquationSeparate(equationRgb, equationAlpha);
	if (!blend)
		glDisable(GL_BLEND);
	if (scissor)
		glEnable(GL_SCISSOR_TEST);
}
}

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
	m_outputGains.clear();
	m_defaultLevel = 1.0f;
	if (cfg.readEntry("Enabled", true))
	{
		m_defaultLevel = SaturationSettings::defaultLevel(cfg);
		const KConfigGroup outputs = cfg.group(SaturationSettings::outputs);
		for (const QString &name : outputs.keyList())
			m_outputLevels.insert(name, SaturationSettings::readLevel(outputs, name, m_defaultLevel));
		const KConfigGroup temperatures = cfg.group(SaturationSettings::temperature);
		const KConfigGroup tints = cfg.group(SaturationSettings::tint);
		for (const QString &name : temperatures.keyList() + tints.keyList())
			m_outputGains.insert(name, channelGains(SaturationSettings::readAdjustment(temperatures, name),
				SaturationSettings::readAdjustment(tints, name)));
	}
	m_paintLevel = m_defaultLevel;
	updateActiveOutputs();
}

void SaturationEffect::updateActiveOutputs()
{
	const auto screens = effects->screens();
	m_active = std::any_of(screens.cbegin(), screens.cend(), [this](LogicalOutput *screen)
	{
		return !qFuzzyCompare(m_outputLevels.value(screen->name(), m_defaultLevel), 1.0f)
			|| m_outputGains.value(screen->name(), neutralGains) != neutralGains;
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
	const QVector3D gains = screen ? m_outputGains.value(screen->name(), neutralGains) : neutralGains;
	const auto paint = [&] { return effects->paintScreen(renderTarget, viewport, mask, region, screen); };
	if (gains == neutralGains)
		return paint();

	const auto adjust = [&]
	{
		const bool transformed = mask & (PAINT_SCREEN_TRANSFORMED | PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS);
		applyWhiteBalance(renderTarget, viewport, transformed ? Region(viewport.deviceRect()) : region, gains);
	};
	// Preserve the success result on KWin versions with fallible paint methods.
	return [&]<typename Paint>(Paint draw)
	{
		if constexpr (std::is_void_v<std::invoke_result_t<Paint>>)
		{
			draw();
			adjust();
		}
		else
		{
			const bool success = draw();
			if (success)
				adjust();
			return success;
		}
	}(paint);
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
