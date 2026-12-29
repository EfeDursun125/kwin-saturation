/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "display_selector.h"
#include "gui_window.h"
#include "effect_toggle.h"

#include <KConfigGroup>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QGridLayout>
#include <QPushButton>
#include <QSaveFile>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyle>
#include <QTemporaryDir>
#include <QtTest>

class GuiTestEffects : public QObject
{
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Effects")
	Q_PROPERTY(QStringList loadedEffects READ loadedEffects)
	Q_PROPERTY(QStringList listOfEffects READ listOfEffects)

public:
	bool loaded = true;
	bool present = true;
	QStringList loadedEffects() const
	{
		return loaded ? QStringList{QStringLiteral("saturationeffect")} : QStringList{};
	}
	QStringList listOfEffects() const
	{
		return present ? QStringList{QStringLiteral("saturationeffect")} : QStringList{};
	}

public slots:
	bool isEffectSupported(const QString &)
	{
		return true;
	}
	bool loadEffect(const QString &)
	{
		loaded = true;
		return true;
	}
	bool isEffectLoaded(const QString &)
	{
		return loaded;
	}
	void reconfigureEffect(const QString &)
	{
	}
};

class GuiWindowTest : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase()
	{
		QVERIFY(QDBusConnection::sessionBus().registerService(QStringLiteral("org.kde.KWin")));
		QVERIFY(QDBusConnection::sessionBus().registerObject(QStringLiteral("/Effects"), &m_effects,
			QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties));
	}

	void init()
	{
		QFile::remove(themeFile());
		QFile::remove(qEnvironmentVariable("XDG_CONFIG_DIRS") + QStringLiteral("/kdeglobals"));
		QApplication::setPalette(QApplication::style()->standardPalette());
		m_effects.present = true;
		m_effects.loaded = true;
		const KSharedConfig::Ptr config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
		config->deleteGroup(QStringLiteral("Effect-saturationeffect"));
		config->deleteGroup(QStringLiteral("Plugins"));
		config->sync();
	}

	void missingPluginAndRecovery()
	{
		m_effects.loaded = false;
		m_effects.present = false;
		DigitalVibranceWindow window;
		window.show();
		auto *const slider = window.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
		auto *const notice = window.findChild<QLabel *>(QStringLiteral("effectNotice"));
		auto *const retry = window.findChild<QPushButton *>(QStringLiteral("retryEffectButton"));
		QVERIFY(slider && notice && retry);
		QTRY_VERIFY(notice->text().contains(QStringLiteral("cannot find")));
		QVERIFY(!slider->isEnabled());
		QVERIFY(!slider->isVisible());
		QVERIFY(retry->isVisible());
		savePreview(window, QStringLiteral("unavailable.png"));
		m_effects.present = true;
		retry->click();
		QTRY_VERIFY(slider->isEnabled());
		QVERIFY(slider->isVisible());
		QVERIFY(!notice->isVisible());
		QVERIFY(!retry->isVisible());
		QTest::qWait(20);
		savePreview(window, QStringLiteral("ready.png"));
	}

	void staleCompositorSizeIsCorrected()
	{
		DigitalVibranceWindow window;
		window.show();
		auto *const slider = window.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
		QVERIFY(slider);
		QTRY_VERIFY(slider->isVisible());
		QTest::qWait(20);
		const QSize fitted = window.size();
		QCOMPARE(fitted.height(), window.minimumHeight());
		// Resizing the native window bypasses the widget's limits, like a late
		// Wayland configure that still carries the height of the checking panel.
		QVERIFY(window.windowHandle());
		window.windowHandle()->resize(fitted.width(), 203);
		QTRY_COMPARE(window.size(), fitted);
		QTest::qWait(20);
		QCOMPARE(window.size(), fitted);
	}

	void pluginIsOffUntilEnabledInKwinrc()
	{
		// KWin leaves an effect without EnabledByDefault unloaded until
		// Plugins/saturationeffectEnabled is written.
		m_effects.loaded = false;
		DigitalVibranceWindow window;
		window.show();
		auto *const badge = window.findChild<QLabel *>(QStringLiteral("statusBadge"));
		auto *const enabled = window.findChild<QCheckBox *>(QStringLiteral("enableCheckBox"));
		QVERIFY(badge && enabled);
		QTRY_COMPARE(badge->text(), QStringLiteral("Paused"));
		QVERIFY(!enabled->isChecked());
		QVERIFY(!m_effects.loaded);
		enabled->setChecked(true);
		QTRY_COMPARE(badge->text(), QStringLiteral("Connected"));
		QVERIFY(KConfigGroup(KSharedConfig::openConfig(QStringLiteral("kwinrc")),
			QStringLiteral("Plugins")).readEntry(QStringLiteral("saturationeffectEnabled"), false));
	}

	void presetsAndKeyboard()
	{
		DigitalVibranceWindow window;
		window.show();
		auto *const slider = window.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
		auto *const preset = window.findChild<QPushButton *>(QStringLiteral("vividPreset"));
		auto *const original = window.findChild<QPushButton *>(QStringLiteral("originalPreset"));
		QVERIFY(slider && preset && original);
		QTRY_VERIFY(slider->isEnabled());
		preset->click();
		QCOMPARE(slider->value(), 35);
		QVERIFY(preset->isChecked());
		preset->click();
		QVERIFY(preset->isChecked());
		original->click();
		QCOMPARE(slider->value(), 20);
		QVERIFY(original->isChecked());
		QVERIFY(!preset->isChecked());
		slider->setFocus();
		QTest::keyClick(slider, Qt::Key_Right);
		QCOMPARE(slider->value(), 21);
		QVERIFY(!original->isChecked());
		QCOMPARE(KConfigGroup(KSharedConfig::openConfig(QStringLiteral("kwinrc")),
			QStringLiteral("Effect-saturationeffect")).readEntry(QStringLiteral("Saturation"), 0.0), 1.05);
	}

	void grayscaleIsFirstPreset()
	{
		DigitalVibranceWindow window;
		window.show();
		auto *const slider = window.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
		auto *const grid = window.findChild<QGridLayout *>(QStringLiteral("presetsGrid"));
		QVERIFY(slider && grid);
		QTRY_VERIFY(slider->isEnabled());
		QCOMPARE(grid->itemAtPosition(0, 0)->widget()->objectName(), QStringLiteral("grayscalePreset"));
		auto *const grayscale = window.findChild<QPushButton *>(QStringLiteral("grayscalePreset"));
		QVERIFY(grayscale);
		grayscale->click();
		QCOMPARE(slider->value(), 0);
		QVERIFY(grayscale->isChecked());
	}

	void independentDisplayLevels()
	{
		KConfigGroup config(KSharedConfig::openConfig(QStringLiteral("kwinrc")), "Effect-saturationeffect");
		KConfigGroup outputs = config.group("Outputs");
		config.writeEntry("Saturation", 1.4);
		config.sync();

		{
			DigitalVibranceWindow window;
			auto *selector = window.findChild<QComboBox *>("displaySelector");
			auto *slider = window.findChild<QSlider *>("vibranceSlider");
			auto *grayscale = window.findChild<QPushButton *>("grayscalePreset");
			auto *enable = window.findChild<QCheckBox *>("enableCheckBox");
			QVERIFY(selector && slider && grayscale && enable);
			QTRY_VERIFY(slider->isEnabled());
			QCOMPARE(selector->count(), 3);
			QCOMPARE(slider->value(), 28);

			selector->setCurrentText(QStringLiteral("DP-1"));
			QCOMPARE(selector->currentText(), QStringLiteral("DP-1"));
			QCOMPARE(slider->value(), 28);
			QVERIFY(outputs.keyList().isEmpty());
			grayscale->click();
			QCOMPARE(outputs.readEntry("DP-1", -1.0), 0.0);

			selector->setCurrentText(QStringLiteral("HDMI-A-1"));
			QCOMPARE(slider->value(), 28);
			slider->setValue(36);
			enable->click();
			QTRY_VERIFY(slider->isEnabled());
			enable->click();
			QCOMPARE(outputs.readEntry("HDMI-A-1", -1.0), 1.8);
			QCOMPARE(config.readEntry("Saturation", -1.0), 1.4);
		}

		DigitalVibranceWindow restored;
		auto *selector = restored.findChild<QComboBox *>("displaySelector");
		auto *slider = restored.findChild<QSlider *>("vibranceSlider");
		auto *reset = restored.findChild<QPushButton *>("useDefaultButton");
		QVERIFY(selector && slider && reset);
		QTRY_VERIFY(slider->isEnabled());
		slider->setValue(20); // change the shared default
		selector->setCurrentText(QStringLiteral("DP-1"));
		QCOMPARE(slider->value(), 0);
		reset->click();
		QVERIFY(!outputs.hasKey("DP-1"));
		QVERIFY(!reset->isEnabled());
		QCOMPARE(slider->value(), 20);
		selector->setCurrentText(QStringLiteral("HDMI-A-1"));
		QCOMPARE(slider->value(), 36);

		// The CLI notifies a running panel when it updates this connector.
		KConfig otherClient(QStringLiteral("kwinrc"));
		KConfigGroup(&otherClient, "Effect-saturationeffect").group("Outputs")
			.writeEntry("HDMI-A-1", 1.25, KConfig::Notify);
		otherClient.sync();
		QTRY_COMPARE(slider->value(), 25);
		QCOMPARE(selector->currentText(), QStringLiteral("HDMI-A-1"));
	}

	void independentDisplayWhiteBalance()
	{
		KConfigGroup config(KSharedConfig::openConfig(QStringLiteral("kwinrc")), "Effect-saturationeffect");
		config.group("Temperature").writeEntry("DP-1", 15);
		config.group("Tint").writeEntry("DP-1", -10);
		config.sync();

		DigitalVibranceWindow window;
		window.show();
		auto *selector = window.findChild<QComboBox *>("displaySelector");
		auto *temperature = window.findChild<QSlider *>("temperatureSlider");
		auto *tint = window.findChild<QSlider *>("tintSlider");
		auto *value = window.findChild<QSpinBox *>("tintValue");
		auto *preset = window.findChild<QPushButton *>("grayscalePreset");
		QVERIFY(selector && temperature && tint && value && preset);
		QTRY_VERIFY(selector->isEnabled());
		QVERIFY(!temperature->isEnabled());
		QVERIFY(!tint->isEnabled());

		selector->setCurrentText(QStringLiteral("DP-1"));
		QTRY_VERIFY(tint->isVisible());
		QVERIFY(window.rect().contains(QRect(tint->mapTo(&window, QPoint()), tint->size())));
		const auto *field = value->findChild<QLineEdit *>();
		QVERIFY(field && field->width() >= field->fontMetrics().horizontalAdvance(QStringLiteral("-100")));
		QCOMPARE(temperature->value(), 15);
		QCOMPARE(tint->value(), -10);
		preset->click();
		QCOMPARE(temperature->value(), 15);
		QCOMPARE(value->value(), -10);

		selector->setCurrentText(QStringLiteral("HDMI-A-1"));
		QCOMPARE(temperature->value(), 0);
		QCOMPARE(tint->value(), 0);
		temperature->setValue(-35);
		value->setValue(42);
		QCOMPARE(tint->value(), 42);
		QCOMPARE(config.group("Temperature").readEntry("HDMI-A-1", 0), -35);
		QCOMPARE(config.group("Tint").readEntry("HDMI-A-1", 0), 42);
		QVERIFY(!config.group("Outputs").hasKey("HDMI-A-1"));
		selector->setCurrentText(QStringLiteral("DP-1"));
		QCOMPARE(temperature->value(), 15);
		QCOMPARE(tint->value(), -10);

		// Reset clears all of this display's colors and leaves the other display alone.
		config.group("Outputs").deleteEntry("DP-1");
		config.group("Temperature").deleteEntry("DP-1");
		tint->setValue(-20);
		auto *reset = window.findChild<QPushButton *>("useDefaultButton");
		QVERIFY(reset && reset->isEnabled()); // tint alone can be reset
		temperature->setValue(30);
		reset->click();
		QCOMPARE(temperature->value(), 0);
		QCOMPARE(tint->value(), 0);
		QVERIFY(!config.group("Temperature").hasKey("DP-1"));
		QVERIFY(!config.group("Tint").hasKey("DP-1"));
		QVERIFY(!reset->isEnabled());
		QCOMPARE(config.group("Temperature").readEntry("HDMI-A-1", 0), -35);
	}

	void displayListOpensInsideTheWindow()
	{
		DigitalVibranceWindow window;
		window.show();
		auto *const selector = window.findChild<QComboBox *>(QStringLiteral("displaySelector"));
		QVERIFY(selector);
		QTRY_VERIFY(selector->isVisible());
		const auto list = [&window]() { return dynamic_cast<DisplayMenu *>(window.focusWidget()); };
		window.activateWindow();

		QTest::mouseClick(selector, Qt::LeftButton);
		QVERIFY(list());
		QTest::keyClick(list(), Qt::Key_Down);
		QCOMPARE(selector->currentIndex(), 0); // moving the highlight doesn't choose
		QTest::keyClick(list(), Qt::Key_Return);
		QCOMPARE(selector->currentText(), QStringLiteral("DP-1"));
		QVERIFY(!list());

		QTest::mouseClick(selector, Qt::LeftButton);
		QPointer<DisplayMenu> menu = list();
		QVERIFY(menu);
		QTest::mouseClick(menu, Qt::LeftButton, {}, selector->mapTo(&window, QPoint(40, selector->height() + 4 + 5 + 10)));
		QCOMPARE(selector->currentIndex(), 0);
		QTRY_VERIFY(!menu);

		// Escape closes the list and leaves the window open.
		selector->showPopup();
		QVERIFY(list());
		QTest::keyClick(list(), Qt::Key_Escape);
		QVERIFY(!list());
		QVERIFY(window.isVisible());

		// A display change closes a list that would be out of date.
		selector->showPopup();
		menu = list();
		QVERIFY(menu);
		emit qApp->screenRemoved(nullptr);
		QTRY_VERIFY(!menu);
		QCOMPARE(selector->count(), 3);
	}

	void disconnectedDisplayKeepsAdjustmentTarget()
	{
		KConfigGroup config(KSharedConfig::openConfig(QStringLiteral("kwinrc")), "Effect-saturationeffect");
		KConfigGroup outputs = config.group("Outputs");
		config.writeEntry("Saturation", 1.0);
		outputs.writeEntry("DP-removed", 0.0);
		config.sync();

		DigitalVibranceWindow window;
		window.show();
		auto *selector = window.findChild<QComboBox *>("displaySelector");
		auto *slider = window.findChild<QSlider *>("vibranceSlider");
		auto *increase = window.findChild<QPushButton *>("increaseButton");
		QVERIFY(selector && slider && increase);
		QTRY_VERIFY(slider->isEnabled());

		// The selector still has the connector that the platform just removed.
		selector->addItem(QStringLiteral("DP-removed"), QStringLiteral("DP-removed"));
		selector->setCurrentText(QStringLiteral("DP-removed"));
		QCOMPARE(slider->value(), 0);

		QTest::mousePress(increase, Qt::LeftButton);
		QVERIFY(increase->isDown());
		emit qApp->screenRemoved(nullptr);
		QTest::mouseRelease(increase, Qt::LeftButton);
		QCOMPARE(config.readEntry("Saturation", -1.0), 1.0);
		QCOMPARE(outputs.readEntry("DP-removed", -1.0), 0.05);

		// Holding the slider track repeats page steps without setting sliderDown.
		QVERIFY(!slider->isSliderDown());
		slider->triggerAction(QAbstractSlider::SliderPageStepAdd);
		emit qApp->screenRemoved(nullptr);
		slider->triggerAction(QAbstractSlider::SliderPageStepAdd);
		QCOMPARE(config.readEntry("Saturation", -1.0), 1.0);
		QCOMPARE(outputs.readEntry("DP-removed", -1.0), 0.55);

		slider->setSliderDown(true);
		emit qApp->screenRemoved(nullptr);
		slider->setSliderPosition(38);
		slider->setSliderDown(false);

		QCOMPARE(config.readEntry("Saturation", -1.0), 1.0);
		QCOMPARE(outputs.readEntry("DP-removed", -1.0), 1.9);
		QCOMPARE(selector->currentData().toString(), QStringLiteral("DP-removed"));
		QCOMPARE(selector->currentText(), QStringLiteral("DP-removed (disconnected)"));
		QCOMPARE(slider->value(), 38);

		QTest::keyClick(selector, Qt::Key_Home);
		QCOMPARE(selector->currentData().toString(), QString());
		QTRY_COMPARE(selector->findData(QStringLiteral("DP-removed")), -1);
		QCOMPARE(slider->value(), 20);

		slider->setValue(24);
		QCOMPARE(config.readEntry("Saturation", -1.0), 1.2);
		QCOMPARE(outputs.readEntry("DP-removed", -1.0), 1.9);
	}

	void themeFallbackAndLiveChanges()
	{
		DigitalVibranceWindow window;
		window.show();
		QCOMPARE(window.palette().color(QPalette::Window), QColor(QStringLiteral("#1a1110")));
		QCOMPARE(window.palette().color(QPalette::Highlight), QColor(QStringLiteral("#ffb4a8")));
		writeTheme(QByteArray(
			"[Colors:View]\nBackgroundNormal=16,32,48\n"
			"[Colors:Window]\nBackgroundNormal=#203040\nForegroundNormal=#ffffff\n"
			"[Colors:Selection]\nBackgroundNormal=#80b4ff\nForegroundActive=#102030\n"));
		QTRY_COMPARE(window.palette().color(QPalette::Window), QColor(QStringLiteral("#102030")));
		auto *const toggle = window.findChild<QCheckBox *>(QStringLiteral("enableCheckBox"));
		QVERIFY(toggle);
		QCOMPARE(toggle->palette().color(QPalette::Highlight), QColor(QStringLiteral("#80b4ff")));
		writeTheme(QByteArray(
			"[Colors:View]\nBackgroundNormal=#fafafa\n"
			"[Colors:Window]\nBackgroundNormal=#eeeeee\nForegroundNormal=#181818\n"
			"[Colors:Button]\nBackgroundNormal=#e8e8e8\nForegroundNormal=#181818\n"
			"[Colors:Selection]\nBackgroundNormal=#0056a0\nForegroundNormal=#ffffff\n"));
		QTRY_COMPARE(window.palette().color(QPalette::Window), QColor(QStringLiteral("#fafafa")));
		QCOMPARE(window.palette().color(QPalette::WindowText), QColor(QStringLiteral("#181818")));
		QCOMPARE(toggle->palette().color(QPalette::HighlightedText), QColor(Qt::white));
		QTest::qWait(400); // let the theme cross-fade finish before the preview
		savePreview(window, QStringLiteral("light-theme.png"));
		QVERIFY(QFile::remove(themeFile()));
		QTRY_COMPARE(window.palette().color(QPalette::Window), QColor(QStringLiteral("#1a1110")));
	}

	void malformedColorsUseFallback()
	{
		writeTheme(QByteArray(
			"[Colors:View]\nBackgroundNormal=999,20,30\n"
			"[Colors:Window]\nForegroundNormal=not-a-color\n"
			"[Colors:Selection]\nBackgroundNormal=#ff0000\n"));
		ApplicationTheme theme;
		QCOMPARE(theme.source(), ApplicationTheme::Source::Fallback);
		QCOMPARE(theme.colors().color(QPalette::Window), QColor(QStringLiteral("#1a1110")));
	}

	void qtPaletteChangesAreObserved()
	{
		ApplicationTheme theme;
		QCOMPARE(theme.source(), ApplicationTheme::Source::Fallback);
		QPalette system = QApplication::palette();
		system.setColor(QPalette::Window, QColor(QStringLiteral("#eeeeff")));
		system.setColor(QPalette::WindowText, QColor(QStringLiteral("#111122")));
		system.setColor(QPalette::Highlight, QColor(QStringLiteral("#553388")));
		QApplication::setPalette(system);
		QTRY_COMPARE(theme.source(), ApplicationTheme::Source::Qt);
		QCOMPARE(theme.colors().color(QPalette::Window), QColor(QStringLiteral("#eeeeff")));
	}

	void systemColorsCascadeAndUserAccentWins()
	{
		QSaveFile system(qEnvironmentVariable("XDG_CONFIG_DIRS") + QStringLiteral("/kdeglobals"));
		QVERIFY(system.open(QIODevice::WriteOnly));
		const QByteArray colors(
			"[Colors:View]\nBackgroundNormal=#102030\n"
			"[Colors:Window]\nForegroundNormal=#ffffff\n"
			"[Colors:Selection]\nBackgroundNormal=#90c0f0\n");
		QCOMPARE(system.write(colors), colors.size());
		QVERIFY(system.commit());
		writeTheme(QByteArray("[Colors:Selection]\nBackgroundNormal=#88ddaa\n"));
		ApplicationTheme theme;
		QCOMPARE(theme.source(), ApplicationTheme::Source::Kde);
		QCOMPARE(theme.colors().color(QPalette::Window), QColor(QStringLiteral("#102030")));
		QCOMPARE(theme.colors().color(QPalette::Highlight), QColor(QStringLiteral("#88ddaa")));
	}

	void toggleSupportsMouseAndKeyboard()
	{
		EffectToggle toggle;
		toggle.setText(QStringLiteral("Enable effect"));
		toggle.resize(toggle.sizeHint());
		toggle.show();
		QSignalSpy changes(&toggle, &QCheckBox::toggled);
		QTest::mouseClick(&toggle, Qt::LeftButton, Qt::NoModifier,
			QPoint(toggle.width() - 12, toggle.height() / 2));
		QVERIFY(toggle.isChecked());
		toggle.setFocus();
		QTest::keyClick(&toggle, Qt::Key_Space);
		QVERIFY(!toggle.isChecked());
		QTest::mouseClick(&toggle, Qt::LeftButton, Qt::NoModifier, QPoint(8, toggle.height() / 2));
		QVERIFY(toggle.isChecked());
		QCOMPARE(changes.count(), 3);
		toggle.setEnabled(false);
		QTest::mouseClick(&toggle, Qt::LeftButton);
		QTest::keyClick(&toggle, Qt::Key_Space);
		QCOMPARE(changes.count(), 3);
	}

	void pausePreservesChosenValue()
	{
		{
			DigitalVibranceWindow window;
			window.show();
			auto *const slider = window.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
			auto *const enabled = window.findChild<QCheckBox *>(QStringLiteral("enableCheckBox"));
			QVERIFY(slider && enabled);
			QTRY_VERIFY(slider->isEnabled());
			slider->setValue(35);
			enabled->setChecked(false);
			QTRY_COMPARE(window.findChild<QLabel *>(QStringLiteral("statusBadge"))->text(), QStringLiteral("Paused"));
			QTest::qWait(20);
			savePreview(window, QStringLiteral("paused.png"));
		}
		DigitalVibranceWindow restored;
		restored.show();
		auto *const slider = restored.findChild<QSlider *>(QStringLiteral("vibranceSlider"));
		auto *const enabled = restored.findChild<QCheckBox *>(QStringLiteral("enableCheckBox"));
		QVERIFY(slider && enabled);
		QTRY_VERIFY(slider->isEnabled());
		QCOMPARE(slider->value(), 35);
		QVERIFY(!enabled->isChecked());
		enabled->setChecked(true);
		QTRY_COMPARE(restored.findChild<QLabel *>(QStringLiteral("statusBadge"))->text(), QStringLiteral("Connected"));
	}

private:
	QString themeFile() const
	{
		return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kdeglobals");
	}

	void writeTheme(const QByteArray &colors)
	{
		QSaveFile file(themeFile());
		QVERIFY(file.open(QIODevice::WriteOnly));
		QCOMPARE(file.write(colors), colors.size());
		QVERIFY(file.commit());
	}

	void savePreview(QWidget &window, const QString &filename)
	{
		const QString directory = qEnvironmentVariable("SATURATION_PREVIEW_DIR");
		if (directory.isEmpty())
			return;
		QVERIFY(QDir().mkpath(directory));
		QVERIFY(window.grab().save(directory + QLatin1Char('/') + filename));
	}

	GuiTestEffects m_effects;
};

int main(int argc, char **argv)
{
	QTemporaryDir config;
	if (!config.isValid())
		return 1;
	qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
	qputenv("XDG_CONFIG_DIRS", (config.path() + QStringLiteral("/system")).toUtf8());
	if (!QDir().mkpath(config.path() + QStringLiteral("/system")))
		return 1;
	QApplication app(argc, argv);
	app.setQuitOnLastWindowClosed(false);
	GuiWindowTest test;
	return QTest::qExec(&test, argc, argv);
}

#include "gui_window_test.moc"
