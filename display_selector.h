/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "motion.h"

#include <QAbstractItemModel>
#include <QComboBox>
#include <QFontInfo>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QTimer>
#include <QVariantAnimation>
#include <algorithm>
#include <utility>

// The open list. It is drawn inside the window instead of in a popup window, so
// it can grow out of the field with rounded corners on every compositor.
class DisplayMenu : public QWidget
{
public:
	DisplayMenu(QComboBox *field, int padX, double factor)
		: QWidget(field->window()), m_field(field), m_padX(padX), m_factor(factor), m_selected(field->currentIndex())
	{
		for (int index = 0; index < field->count(); ++index)
			m_rows << field->itemText(index);
		setPalette(field->palette());
		setFont(field->font());
		setMouseTracking(true);
		setCursor(Qt::PointingHandCursor);
		setGeometry(parentWidget()->rect());

		m_rowHeight = field->height() + 4;
		const QRect anchor(field->mapTo(parentWidget(), QPoint(0, 0)), field->size());
		const int height = int(m_rows.size()) * m_rowHeight + 2 * inset;
		const int top = std::max(0, std::min(anchor.bottom() + 1 + gap, this->height() - height - gap));
		m_card = QRect(anchor.left(), top, anchor.width(), height);

		watch(m_openMotion, m_open);
		watch(m_fadeMotion, m_fade);
		watch(m_topMotion, m_top);
		watch(m_bottomMotion, m_bottom);
		watch(m_hoverMotion, m_hover);
		watch(m_pressMotion, m_press);
		m_top = rowTop(m_selected);
		m_bottom = m_top + m_rowHeight;

		show();
		raise();
		setFocus(Qt::PopupFocusReason);
		animate(m_openMotion, m_open, 1.0, 500, Motion::spatial());
		animate(m_fadeMotion, m_fade, 1.0, 150);
	}

	void dismiss()
	{
		if (m_closing)
			return;
		m_closing = true;
		setAttribute(Qt::WA_TransparentForMouseEvents);
		if (qRound(150 * m_factor) <= 0 || !isVisible())
		{
			hide();
			deleteLater();
			return;
		}
		QTimer::singleShot(qRound(200 * m_factor), this, &QObject::deleteLater);
		animate(m_openMotion, m_open, 0.0, 200);
		animate(m_fadeMotion, m_fade, 0.0, 150);
	}

protected:
	bool event(QEvent *event) override
	{
		// Escape closes the list, not the window behind it.
		if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape)
			event->accept();
		return QWidget::event(event);
	}

	void keyPressEvent(QKeyEvent *event) override
	{
		const int last = int(m_rows.size()) - 1;
		const int current = m_current < 0 ? m_selected : m_current;
		switch (event->key())
		{
		case Qt::Key_Up: highlight(std::max(0, current - 1)); break;
		case Qt::Key_Down: highlight(std::min(last, current + 1)); break;
		case Qt::Key_Home: highlight(0); break;
		case Qt::Key_End: highlight(last); break;
		case Qt::Key_Return:
		case Qt::Key_Enter:
		case Qt::Key_Space: choose(current); break;
		case Qt::Key_Escape:
		case Qt::Key_Tab: m_field->hidePopup(); break;
		default: QWidget::keyPressEvent(event);
		}
	}

	void focusOutEvent(QFocusEvent *) override
	{
		if (!m_closing)
			m_field->hidePopup();
	}

	void mouseMoveEvent(QMouseEvent *event) override
	{
		highlight(rowAt(event->position().toPoint()));
	}

	void leaveEvent(QEvent *) override
	{
		highlight(-1);
	}

	void mousePressEvent(QMouseEvent *event) override
	{
		const int row = rowAt(event->position().toPoint());
		if (row < 0)
		{
			if (!m_card.contains(event->position().toPoint()))
				m_field->hidePopup();
			return;
		}
		highlight(row);
		m_pressed = row;
		animate(m_pressMotion, m_press, 1.0, 100);
	}

	void mouseReleaseEvent(QMouseEvent *event) override
	{
		const int pressed = std::exchange(m_pressed, -1);
		animate(m_pressMotion, m_press, 0.0, 350, Motion::spatialFast());
		if (pressed >= 0 && pressed == rowAt(event->position().toPoint()))
			choose(pressed);
	}

	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		painter.setOpacity(std::clamp(m_fade, 0.0, 1.0));

		// The card grows down from the field; its corners open from 8 to 16 px.
		const double reveal = m_rowHeight + (m_card.height() - m_rowHeight) * m_open;
		const double radius = 8.0 + 8.0 * m_open;
		const QRectF card(m_card.left() + 0.5, m_card.top() + 0.5, m_card.width() - 1.0, reveal - 1.0);
		painter.setPen(QPen(palette().color(QPalette::Midlight), 1.0));
		painter.setBrush(palette().color(QPalette::Button));
		painter.drawRoundedRect(card, radius, radius);
		QPainterPath clip;
		clip.addRoundedRect(card, radius, radius);
		painter.setClipPath(clip);

		// Concentric with the card: 16 minus the 1 px border and 4 px padding.
		constexpr double rowRadius = 16.0 - inset;
		const double left = m_card.left() + inset;
		const double width = m_card.width() - 2.0 * inset;
		painter.setPen(Qt::NoPen);
		painter.setBrush(palette().color(QPalette::AlternateBase));
		painter.drawRoundedRect(QRectF(left, rowTop(m_selected), width, m_rowHeight), rowRadius, rowRadius);

		QColor layer = palette().color(QPalette::ButtonText);
		layer.setAlphaF(std::clamp(0.08 * m_hover + 0.04 * m_press, 0.0, 1.0));
		painter.setBrush(layer);
		const double pressedRadius = rowRadius - 5.0 * m_press;
		painter.drawRoundedRect(QRectF(left, m_top, width, m_bottom - m_top), pressedRadius, pressedRadius);

		const double shown = std::clamp(m_fade, 0.0, 1.0);
		for (int row = 0; row < m_rows.size(); ++row)
		{
			// Each label appears as the card's edge passes it.
			const double passed = (m_card.top() + reveal - rowTop(row)) / m_rowHeight;
			painter.setOpacity(shown * std::clamp(passed, 0.0, 1.0));
			const QColor text = palette().color(row == m_selected ? QPalette::BrightText : QPalette::ButtonText);
			painter.setPen(text);
			const QRectF label(left + m_padX, rowTop(row), width - 2 * m_padX - 24, m_rowHeight);
			painter.drawText(label, Qt::AlignLeft | Qt::AlignVCenter,
				fontMetrics().elidedText(m_rows[row], Qt::ElideMiddle, int(label.width())));
			if (row != m_selected)
				continue;
			const QPointF end(left + width - m_padX, label.center().y());
			painter.setPen(QPen(text, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
			painter.drawPolyline(QPolygonF({end + QPointF(-10.0, 0.0), end + QPointF(-6.5, 3.5), end + QPointF(0.0, -3.5)}));
		}
	}

private:
	static constexpr int inset = 5; // 1 px border and 4 px padding
	static constexpr int gap = 4;

	void watch(QVariantAnimation &animation, double &value)
	{
		connect(&animation, &QVariantAnimation::valueChanged, this, [this, &value](const QVariant &next)
		{
			value = next.toDouble();
			update();
		});
	}

	void animate(QVariantAnimation &animation, double &value, double to, int milliseconds,
		const QEasingCurve &easing = Motion::standard())
	{
		Motion::run(animation, value, to, milliseconds, m_factor, isVisible(),
			[this, &value](double next) { value = next; update(); }, easing);
	}

	double rowTop(int row) const
	{
		return m_card.top() + inset + row * m_rowHeight;
	}

	int rowAt(const QPoint &position) const
	{
		const QRect rows = m_card.adjusted(inset, inset, -inset, -inset);
		return rows.contains(position) ? (position.y() - rows.top()) / m_rowHeight : -1;
	}

	// One highlight glides between rows; the edge moving ahead arrives first.
	void highlight(int row)
	{
		if (row == m_current)
			return;
		const bool glide = m_current >= 0;
		m_current = row;
		animate(m_hoverMotion, m_hover, row < 0 ? 0.0 : 1.0, 150);
		if (row < 0)
			return;
		const double top = rowTop(row);
		const bool down = top > m_top;
		animate(m_topMotion, m_top, top, !glide ? 0 : down ? 250 : 150);
		animate(m_bottomMotion, m_bottom, top + m_rowHeight, !glide ? 0 : down ? 150 : 250);
	}

	void choose(int row)
	{
		// The signals can rebuild the field's list, so close first.
		QComboBox *const field = m_field;
		const QString text = m_rows[row];
		field->hidePopup();
		field->setCurrentIndex(row);
		emit field->activated(row);
		emit field->textActivated(text);
	}

	QComboBox *const m_field;
	const int m_padX;
	const double m_factor;
	const int m_selected;
	QStringList m_rows;
	QRect m_card;
	int m_rowHeight = 0;
	int m_current = -1;
	int m_pressed = -1;
	bool m_closing = false;
	QVariantAnimation m_openMotion, m_fadeMotion, m_topMotion, m_bottomMotion, m_hoverMotion, m_pressMotion;
	double m_open = 0.0, m_fade = 0.0, m_top = 0.0, m_bottom = 0.0, m_hover = 0.0, m_press = 0.0;
};

// Keeps QComboBox's keyboard and accessibility behavior and draws a field that
// matches the panel's buttons. Open, its corners round out and the arrow turns.
class DisplaySelector : public QComboBox
{
public:
	explicit DisplaySelector(QWidget *parent = nullptr) : QComboBox(parent)
	{
		setCursor(Qt::PointingHandCursor);
		// Like the presets: a click shouldn't leave a focus border behind.
		setFocusPolicy(Qt::TabFocus);
		watch(m_openMotion, m_open);
		watch(m_activeMotion, m_active);
		// Displays can come and go while the list is open.
		connect(model(), &QAbstractItemModel::rowsRemoved, this, &DisplaySelector::hidePopup);
		connect(model(), &QAbstractItemModel::rowsInserted, this, &DisplaySelector::hidePopup);
	}

	// Plasma's animation speed; 0 turns the motion off.
	void setAnimationFactor(double factor)
	{
		m_factor = factor;
	}

	QSize sizeHint() const override
	{
		return QSize(160, fontMetrics().height() + 2 * padY() + 2);
	}

	QSize minimumSizeHint() const override
	{
		return QSize(80, sizeHint().height());
	}

	void showPopup() override
	{
		if (m_menu || count() == 0)
			return;
		m_returnFocus = hasFocus();
		m_menu = new DisplayMenu(this, padX(), m_factor);
		setOpen(true);
	}

	void hidePopup() override
	{
		if (!m_menu)
			return;
		DisplayMenu *const menu = m_menu;
		m_menu = nullptr;
		menu->dismiss();
		if (m_returnFocus)
			setFocus(Qt::PopupFocusReason);
		else
			menu->clearFocus();
		setOpen(false);
	}

protected:
	void mousePressEvent(QMouseEvent *event) override
	{
		if (event->button() == Qt::LeftButton)
			showPopup();
	}

	void mouseReleaseEvent(QMouseEvent *) override
	{
	}

	void hideEvent(QHideEvent *event) override
	{
		hidePopup();
		QComboBox::hideEvent(event);
	}

	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setRenderHint(QPainter::Antialiasing);
		const QColor rest = palette().color(underMouse() ? QPalette::Mid : QPalette::Midlight);
		const QColor highlight = palette().color(QPalette::Highlight);
		const double active = hasFocus() ? 1.0 : std::clamp(m_active, 0.0, 1.0);
		painter.setPen(QPen(QColor::fromRgbF(rest.redF() + (highlight.redF() - rest.redF()) * active,
			rest.greenF() + (highlight.greenF() - rest.greenF()) * active,
			rest.blueF() + (highlight.blueF() - rest.blueF()) * active), 1.0));
		painter.setBrush(palette().color(QPalette::Button));
		const double radius = 7.5 + (height() / 2.0 - 8.0) * m_open;
		painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

		const QColor text = palette().color(QPalette::ButtonText);
		painter.setPen(text);
		const QRect label = rect().adjusted(1 + padX(), 0, -padX() - 24, 0);
		painter.drawText(label, Qt::AlignLeft | Qt::AlignVCenter,
			fontMetrics().elidedText(currentText(), Qt::ElideMiddle, label.width()));

		painter.translate(width() - 1 - padX() - 5.0, height() / 2.0);
		painter.rotate(180.0 * m_open);
		painter.setPen(QPen(text, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		painter.drawPolyline(QPolygonF({QPointF(-4.0, -2.0), QPointF(0.0, 2.0), QPointF(4.0, -2.0)}));
	}

private:
	// The same padding as the panel's buttons.
	int padY() const
	{
		return qRound(QFontInfo(font()).pixelSize() * 0.5);
	}

	int padX() const
	{
		return padY() + qRound((fontMetrics().height() - fontMetrics().capHeight()) / 2.0);
	}

	void watch(QVariantAnimation &animation, double &value)
	{
		connect(&animation, &QVariantAnimation::valueChanged, this, [this, &value](const QVariant &next)
		{
			value = next.toDouble();
			update();
		});
	}

	void setOpen(bool open)
	{
		const double target = open ? 1.0 : 0.0;
		Motion::run(m_openMotion, m_open, target, 350, m_factor, isVisible(),
			[this](double value) { m_open = value; update(); }, Motion::spatialFast());
		Motion::run(m_activeMotion, m_active, target, 150, m_factor, isVisible(),
			[this](double value) { m_active = value; update(); });
	}

	QPointer<DisplayMenu> m_menu;
	QVariantAnimation m_openMotion, m_activeMotion;
	double m_open = 0.0;
	double m_active = 0.0;
	double m_factor = 1.0;
	bool m_returnFocus = false;
};
