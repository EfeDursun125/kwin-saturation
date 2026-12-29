/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <QApplication>
#include <QImage>
#include <QScreen>
#include <QTimer>
#include <QWidget>
#include <cstdlib>
#include <iostream>

namespace
{
bool closeColor(const QColor &a, const QColor &b)
{
	return std::abs(a.red() - b.red()) <= 3
		&& std::abs(a.green() - b.green()) <= 3
		&& std::abs(a.blue() - b.blue()) <= 3;
}

int checkImages(char **files)
{
	QImage baseline(QString::fromLocal8Bit(files[0]));
	QImage corrected(QString::fromLocal8Bit(files[1]));
	QImage swapped(QString::fromLocal8Bit(files[2]));
	QImage restored(QString::fromLocal8Bit(files[3]));
	for (const QImage *image : {&baseline, &corrected, &swapped, &restored})
	{
		if (image->size() != QSize(960, 360))
			return 1;
		std::cout << "Left: " << image->pixelColor(240, 150).name().toStdString()
			<< " Right: " << image->pixelColor(720, 150).name().toStdString() << '\n';
	}

	const QPoint left(240, 150);
	const QPoint right(720, 150);
	const QColor gray = baseline.pixelColor(left);
	const QColor original = baseline.pixelColor(right);
	const QColor correction = corrected.pixelColor(right);
	return !(gray.red() > 50 && closeColor(gray, QColor(gray.red(), gray.red(), gray.red()))
		&& closeColor(original, QColor(210, 40, 60))
		&& !closeColor(correction, original)
		&& !closeColor(correction, QColor(correction.red(), correction.red(), correction.red()))
		&& closeColor(corrected.pixelColor(left), gray)
		&& closeColor(swapped.pixelColor(left), correction)
		&& closeColor(swapped.pixelColor(right), gray)
		&& closeColor(restored.pixelColor(left), original)
		&& closeColor(restored.pixelColor(right), gray));
}

int checkWhiteBalance(char **files)
{
	const QImage adjusted(QString::fromLocal8Bit(files[0]));
	const QImage repeated(QString::fromLocal8Bit(files[1]));
	const QImage reversed(QString::fromLocal8Bit(files[2]));
	const QImage paused(QString::fromLocal8Bit(files[3]));
	const QImage neutral(QString::fromLocal8Bit(files[4]));
	const QPoint left(240, 70), right(720, 70);
	for (const QImage *image : {&adjusted, &repeated, &reversed, &paused, &neutral})
	{
		if (image->size() != QSize(960, 360))
			return 1;
		std::cout << "White left: " << image->pixelColor(left).name().toStdString()
			<< " Right: " << image->pixelColor(right).name().toStdString() << '\n';
	}
	const QColor cool = adjusted.pixelColor(left), magenta = adjusted.pixelColor(right);
	const QColor warm = reversed.pixelColor(left), green = reversed.pixelColor(right);
	const QColor coolGray = adjusted.pixelColor(240, 150);
	const QColor white(Qt::white);
	return !(cool.blue() > cool.green() && cool.green() > cool.red()
		&& warm.red() > warm.green() && warm.green() > warm.blue()
		&& magenta.red() > magenta.green() && magenta.blue() > magenta.green()
		&& green.green() > green.red() && green.green() > green.blue()
		&& coolGray.blue() > coolGray.green() && coolGray.green() > coolGray.red()
		&& closeColor(cool, repeated.pixelColor(left)) && closeColor(magenta, repeated.pixelColor(right))
		&& closeColor(paused.pixelColor(left), white) && closeColor(paused.pixelColor(right), white)
		&& closeColor(neutral.pixelColor(left), white) && closeColor(neutral.pixelColor(right), white));
}
}

int main(int argc, char **argv)
{
	if (argc == 5)
	{
		QCoreApplication app(argc, argv);
		return checkImages(argv + 1);
	}
	if (argc == 7 && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--white-balance"))
	{
		QCoreApplication app(argc, argv);
		return checkWhiteBalance(argv + 2);
	}

	QApplication app(argc, argv);
	app.setDesktopFileName(QStringLiteral("vibranceprobe"));
	for (const QScreen *screen : app.screens())
		std::cout << screen->name().toStdString() << ' ' << screen->geometry().x() << std::endl;

	QWidget window;
	window.setWindowFlags(Qt::FramelessWindowHint);
	window.setStyleSheet(QStringLiteral("background-color: rgb(210, 40, 60)"));
	window.setFixedSize(880, 220);
	QWidget white(&window);
	white.setStyleSheet(QStringLiteral("background-color: white"));
	white.setGeometry(0, 0, 880, 60);
	QWidget damage(&white);
	damage.setGeometry(20, 20, 20, 20);
	QTimer timer;
	QObject::connect(&timer, &QTimer::timeout, &damage, [&damage]
	{
		damage.setVisible(!damage.isVisible());
	});
	damage.setStyleSheet(QStringLiteral("background-color: black"));
	timer.start(150);
	window.show();
	return app.exec();
}
