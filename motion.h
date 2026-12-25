/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QEasingCurve>
#include <QPointF>
#include <QVariantAnimation>
#include <QtMath>

// Shared motion for the window's small animations: one easing curve, and
// durations scaled by Plasma's animation speed (0 turns animations off).
namespace Motion
{
inline QEasingCurve standard()
{
	QEasingCurve curve(QEasingCurve::BezierSpline);
	curve.addCubicBezierSegment(QPointF(0.2, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
	return curve;
}

// Material 3 Expressive springs as curves. Spatial ones move position, size and
// corners and overshoot a little; colour and opacity use standard() instead.
inline QEasingCurve spatial()
{
	QEasingCurve curve(QEasingCurve::BezierSpline);
	curve.addCubicBezierSegment(QPointF(0.38, 1.21), QPointF(0.22, 1.0), QPointF(1.0, 1.0));
	return curve;
}

inline QEasingCurve spatialFast()
{
	QEasingCurve curve(QEasingCurve::BezierSpline);
	curve.addCubicBezierSegment(QPointF(0.42, 1.67), QPointF(0.21, 0.9), QPointF(1.0, 1.0));
	return curve;
}

// Runs animation from one value to another, or sets the value at once when
// motion is off or nothing is on screen to see it move.
template<typename Setter>
void run(QVariantAnimation &animation, double from, double to, int milliseconds, double factor, bool visible, Setter set,
	const QEasingCurve &easing = standard())
{
	animation.stop();
	const int duration = qRound(milliseconds * factor);
	if (duration <= 0 || !visible || qFuzzyCompare(from + 1.0, to + 1.0))
	{
		set(to);
		return;
	}
	animation.setStartValue(from);
	animation.setEndValue(to);
	animation.setDuration(duration);
	animation.setEasingCurve(easing);
	animation.start();
}
}
