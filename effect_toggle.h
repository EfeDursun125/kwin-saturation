/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "motion.h"

#include <QCheckBox>
#include <QPainter>
#include <QVariantAnimation>
#include <algorithm>

// Keep QCheckBox's keyboard and accessibility behavior while drawing a switch.
// The thumb glides between ends, the track colour fades, and the thumb widens
// a little while pressed.
class EffectToggle : public QCheckBox
{
public:
	explicit EffectToggle(QWidget *parent = nullptr) : QCheckBox(parent)
	{
		setCursor(Qt::PointingHandCursor);
		setFocusPolicy(Qt::StrongFocus);
		setAccessibleName(tr("Enable saturation effect"));
		watch(m_travel, m_position);
		watch(m_fade, m_fill);
		watch(m_squash, m_press);
		connect(this, &QAbstractButton::pressed, this, [this]() { animatePress(true); });
		connect(this, &QAbstractButton::released, this, [this]() { animatePress(false); });
	}

	QSize sizeHint() const override
	{
		return QSize(fontMetrics().horizontalAdvance(text()) + 64,
			std::max(32, fontMetrics().height() + 12));
	}

	QSize minimumSizeHint() const override
	{
		return sizeHint();
	}

	// Plasma's animation speed; 0 turns the motion off.
	void setAnimationFactor(double factor)
	{
		m_factor = factor;
	}

protected:
	bool hitButton(const QPoint &position) const override
	{
		return rect().contains(position);
	}

	void checkStateSet() override
	{
		QCheckBox::checkStateSet();
		const double target = isChecked() ? 1.0 : 0.0;
		Motion::run(m_travel, m_position, target, 250, m_factor, isVisible(), [this](double v) { m_position = v; update(); });
		Motion::run(m_fade, m_fill, target, 150, m_factor, isVisible(), [this](double v) { m_fill = v; update(); });
	}

	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		if (!isEnabled())
			painter.setOpacity(0.45);

		painter.setPen(palette().color(QPalette::WindowText));
		painter.drawText(QRect(4, 0, width() - 60, height()), Qt::AlignLeft | Qt::AlignVCenter, text());

		const QRectF track(width() - 48, (height() - 24) / 2.0, 44, 24);
		QColor outline = palette().color(QPalette::Mid);
		outline.setAlphaF(outline.alphaF() * (1.0 - m_fill));
		painter.setPen(m_fill < 1.0 ? QPen(outline, 1.5) : QPen(Qt::NoPen));
		painter.setBrush(mix(palette().color(QPalette::Button), palette().color(QPalette::Highlight), m_fill));
		painter.drawRoundedRect(track, 12, 12);

		// Concentric with the track: 4 px inset, radius 12 - 4 = 8. Pressed, it
		// grows 6 px wide and 2 px shorter, and keeps the same 4 px end inset.
		const double thumbWidth = 16.0 + 6.0 * m_press;
		const double thumbHeight = 16.0 - 2.0 * m_press;
		const double left = track.left() + 4.0 + m_position * (track.width() - 8.0 - thumbWidth);
		const QRectF thumb(left, track.center().y() - thumbHeight / 2.0, thumbWidth, thumbHeight);
		painter.setPen(Qt::NoPen);
		painter.setBrush(mix(palette().color(QPalette::WindowText), palette().color(QPalette::HighlightedText), m_fill));
		painter.drawRoundedRect(thumb, thumbHeight / 2.0, thumbHeight / 2.0);
	}

private:
	void watch(QVariantAnimation &animation, double &value)
	{
		connect(&animation, &QVariantAnimation::valueChanged, this, [this, &value](const QVariant &next)
		{
			value = next.toDouble();
			update();
		});
	}

	void animatePress(bool down)
	{
		Motion::run(m_squash, m_press, down ? 1.0 : 0.0, 100, m_factor, isVisible(), [this](double v) { m_press = v; update(); });
	}

	static QColor mix(const QColor &from, const QColor &to, double amount)
	{
		return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * amount,
			from.greenF() + (to.greenF() - from.greenF()) * amount,
			from.blueF() + (to.blueF() - from.blueF()) * amount,
			from.alphaF() + (to.alphaF() - from.alphaF()) * amount);
	}

	QVariantAnimation m_travel;
	QVariantAnimation m_fade;
	QVariantAnimation m_squash;
	double m_position = 0.0;
	double m_fill = 0.0;
	double m_press = 0.0;
	double m_factor = 1.0;
};
