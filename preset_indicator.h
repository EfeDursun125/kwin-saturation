/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "motion.h"

#include <QEvent>
#include <QPainter>
#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>
#include <array>

// A ring that marks the selected preset and glides between buttons. The edge
// moving ahead arrives first and the edge behind follows, so the ring
// stretches toward the new button and settles on it.
class PresetIndicator : public QWidget
{
public:
	explicit PresetIndicator(QWidget *parent) : QWidget(parent)
	{
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setFocusPolicy(Qt::NoFocus);
		setGeometry(parent->rect());
		parent->installEventFilter(this);
		std::size_t index = 0;
		for (; index < m_edges.size(); ++index)
		{
			connect(&m_edges[index], &QVariantAnimation::valueChanged, this, [this, index](const QVariant &value)
			{
				m_rect[index] = value.toDouble();
				update();
			});
		}
		raise();
	}

	void setAnimationFactor(double factor)
	{
		m_factor = factor;
	}

	void setColor(const QColor &color)
	{
		m_color = color;
		update();
	}

	// Marks button, or nothing when button is null.
	void moveTo(QWidget *button)
	{
		if (button == m_target)
			return;
		if (m_target)
			m_target->removeEventFilter(this);
		const bool glide = m_target && button && isVisible();
		m_target = button;
		if (!button)
		{
			update();
			return;
		}
		button->installEventFilter(this);
		const std::array<double, 4> target = edges(button);
		std::size_t index = 0;
		for (; index < m_edges.size(); ++index)
		{
			// Left and top lead when they decrease, right and bottom when they grow.
			const bool leading = index < 2 ? target[index] < m_rect[index] : target[index] > m_rect[index];
			Motion::run(m_edges[index], m_rect[index], target[index], leading ? 150 : 250, m_factor, glide,
				[this, index](double value) { m_rect[index] = value; update(); });
		}
	}

protected:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() == QEvent::Resize || event->type() == QEvent::Move)
		{
			if (object == parent())
				setGeometry(parentWidget()->rect());
			else if (object == m_target)
				snap();
		}
		return QWidget::eventFilter(object, event);
	}

	void paintEvent(QPaintEvent *) override
	{
		if (!m_target)
			return;
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setPen(QPen(m_color, 1.0));
		painter.setBrush(Qt::NoBrush);
		// Same 8 px corners as the buttons; the 1 px pen sits on their border.
		painter.drawRoundedRect(QRectF(m_rect[0] + 0.5, m_rect[1] + 0.5,
			m_rect[2] - m_rect[0] - 1.0, m_rect[3] - m_rect[1] - 1.0), 7.5, 7.5);
	}

private:
	static std::array<double, 4> edges(const QWidget *button)
	{
		const QRect geometry = button->geometry();
		return {double(geometry.left()), double(geometry.top()),
			double(geometry.left() + geometry.width()), double(geometry.top() + geometry.height())};
	}

	void snap()
	{
		const std::array<double, 4> target = edges(m_target);
		std::size_t index = 0;
		for (; index < m_edges.size(); ++index)
		{
			m_edges[index].stop();
			m_rect[index] = target[index];
		}
		update();
	}

	QPointer<QWidget> m_target;
	std::array<QVariantAnimation, 4> m_edges;
	std::array<double, 4> m_rect{};
	QColor m_color;
	double m_factor = 1.0;
};
