/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "gui_window.h"
#include "preset_indicator.h"
#include "motion.h"
#include "saturation_settings.h"
#include "ui_saturation_window.h"

#include <KConfigGroup>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPointer>
#include <QResizeEvent>
#include <QScreen>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSystemTrayIcon>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>
#include <new>
#include <iostream>

namespace
{
constexpr std::array<int, 6> presetValues{0, 20, 23, 28, 35, 40};
const QString pluginKey = QStringLiteral("saturationeffectEnabled");

void reconfigureEffect(bool enabledChanged)
{
	QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
		QStringLiteral("/Effects"), QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("reconfigureEffect"));
	message << QStringLiteral("saturationeffect");
	message.setAutoStartService(false);
	QDBusConnection::sessionBus().send(message);
	if (!enabledChanged)
		return;

	message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
		QStringLiteral("/KWin"), QStringLiteral("org.kde.KWin"), QStringLiteral("reconfigure"));
	message.setAutoStartService(false);
	QDBusConnection::sessionBus().send(message);
}
}

namespace
{
// A picture of the window in its old colours that fades out over the new
// ones, so a theme change blends instead of flashing.
class CrossFade : public QWidget
{
public:
	CrossFade(QWidget *window, int duration) : QWidget(window), m_snapshot(window->grab())
	{
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setGeometry(window->rect());
		connect(&m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &value)
		{
			m_opacity = value.toDouble();
			update();
		});
		connect(&m_fade, &QVariantAnimation::finished, this, &QObject::deleteLater);
		m_fade.setStartValue(1.0);
		m_fade.setEndValue(0.0);
		m_fade.setDuration(duration);
		m_fade.setEasingCurve(Motion::standard());
		raise();
		show();
		m_fade.start();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.setOpacity(m_opacity);
		painter.drawPixmap(0, 0, m_snapshot);
	}

private:
	const QPixmap m_snapshot;
	QVariantAnimation m_fade;
	double m_opacity = 1.0;
};
}

DigitalVibranceWindow::DigitalVibranceWindow(QWidget *parent)
	: QWidget(parent)
	, m_ui(new(std::nothrow) Ui::SaturationWindow)
	, m_config(KSharedConfig::openConfig(QStringLiteral("kwinrc")))
	, m_configWatcher(KConfigWatcher::create(m_config))
{
	if (!m_ui)
	{
		std::cerr << "Cannot create the saturation window: insufficient memory.\n";
		QTimer::singleShot(0, qApp, &QApplication::quit);
		return;
	}

	m_ui->setupUi(this);
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	setWindowIcon(QIcon(QStringLiteral(":/kwin-saturation.svg")));
	connect(&m_theme, &ApplicationTheme::colorsChanged, this, &DigitalVibranceWindow::applyTheme);
	applyTheme();

	m_presets = {m_ui->grayscalePreset, m_ui->originalPreset, m_ui->cinemaPreset,
		m_ui->boostPreset, m_ui->vividPreset, m_ui->strongPreset};
	m_presetIndicator = new PresetIndicator(m_ui->grayscalePreset->parentWidget());
	m_presetIndicator->setAnimationFactor(m_theme.animationFactor());
	m_presetIndicator->setColor(m_theme.colors().color(QPalette::Highlight));

	std::size_t index = 0;
	for (; index < m_presets.size(); ++index)
	{
		// A click shouldn't leave a focus border that jumps ahead of the gliding ring.
		m_presets[index]->setFocusPolicy(Qt::TabFocus);
		connect(m_presets[index], &QPushButton::clicked, this, [this, index]()
		{
			setSaturation(presetValues[index]);
		});
	}
	connect(m_ui->vibranceSlider, &QSlider::valueChanged, this, &DigitalVibranceWindow::setSaturation);
	connect(m_ui->temperatureSlider, &QSlider::valueChanged, this, [this](int value)
	{
		setAdjustment(SaturationSettings::temperature, value);
	});
	connect(m_ui->tintSlider, &QSlider::valueChanged, this, [this](int value)
	{
		setAdjustment(SaturationSettings::tint, value);
	});
	connect(m_ui->temperatureValue, &QSpinBox::valueChanged, m_ui->temperatureSlider, &QSlider::setValue);
	connect(m_ui->tintValue, &QSpinBox::valueChanged, m_ui->tintSlider, &QSlider::setValue);
	connect(m_ui->displaySelector, &QComboBox::currentIndexChanged, this, &DigitalVibranceWindow::loadSelectedColors);
	connect(m_ui->displaySelector, &QComboBox::activated, this, &DigitalVibranceWindow::refreshDisplays, Qt::QueuedConnection);
	connect(qApp, &QGuiApplication::screenAdded, this, &DigitalVibranceWindow::refreshDisplays);
	connect(qApp, &QGuiApplication::screenRemoved, this, &DigitalVibranceWindow::refreshDisplays);
	connect(m_configWatcher.data(), &KConfigWatcher::configChanged, this, &DigitalVibranceWindow::loadSelectedColors);
	connect(m_ui->useDefaultButton, &QPushButton::clicked, this, [this]()
	{
		const QString output = m_ui->displaySelector->currentData().toString();
		KConfigGroup config(m_config, SaturationSettings::group);
		for (const char *name : {SaturationSettings::outputs, SaturationSettings::temperature, SaturationSettings::tint})
			config.group(name).deleteEntry(output);
		applyColorChange();
	});
	connect(m_ui->decreaseButton, &QPushButton::clicked, this, [this]()
	{
		m_ui->vibranceSlider->setValue(m_ui->vibranceSlider->value() - 1);
	});
	connect(m_ui->increaseButton, &QPushButton::clicked, this, [this]()
	{
		m_ui->vibranceSlider->setValue(m_ui->vibranceSlider->value() + 1);
	});
	connect(m_ui->enableCheckBox, &QCheckBox::toggled, this, &DigitalVibranceWindow::setEffectEnabled);
	connect(m_ui->retryEffectButton, &QPushButton::clicked, this, [this]()
	{
		m_effectMonitor.refresh(true);
	});
	connect(&m_effectMonitor, &EffectStatusMonitor::statusChanged, this, &DigitalVibranceWindow::updateUIState);

	auto *const quitShortcut = new(std::nothrow) QShortcut(QKeySequence::Quit, this);
	if (quitShortcut)
		connect(quitShortcut, &QShortcut::activated, qApp, &QApplication::quit);
	auto *const closeShortcut = new(std::nothrow) QShortcut(QKeySequence(Qt::Key_Escape), this);
	if (closeShortcut)
		connect(closeShortcut, &QShortcut::activated, this, &QWidget::close);

	setupTray();
	refreshDisplays();
	m_effectMonitor.refresh(true);
	fitToContents();
	if (const QScreen *const screen = QGuiApplication::primaryScreen())
		move(screen->availableGeometry().center() - rect().center());
}

DigitalVibranceWindow::~DigitalVibranceWindow() = default;

void DigitalVibranceWindow::applyTheme()
{
	const int fadeDuration = qRound(250 * m_theme.animationFactor());
	if (isVisible() && fadeDuration > 0)
	{
		delete m_crossFade;
		m_crossFade = new CrossFade(this, fadeDuration);
	}
	// Button padding follows the font: half an em above and below, and the same
	// visible gap at the sides as above the capitals (line box minus cap height).
	const QFontMetricsF buttonFont(font());
	const int buttonPadY = qRound(QFontInfo(font()).pixelSize() * 0.5);
	const int buttonPadX = buttonPadY + qRound((buttonFont.height() - buttonFont.capHeight()) / 2.0);
	QString stylesheet = QStringLiteral(
		"QWidget#SaturationWindow { background: palette(window); }"
		"QLabel, QCheckBox { color: palette(window-text); }"
		"QLabel#titleLabel { font-size: 24px; font-weight: 600; }"
		"QLabel#subtitleLabel, QLabel#descriptionLabel, QLabel#footerLabel { color: %1; }"
		"QLabel#statusBadge { color: palette(highlight); }"
		"QLabel#percentageLabel { font-size: 56px; font-weight: 500; }"
		"QLabel#presetsLabel { font-weight: 600; }"
		"QLabel#minimumLabel, QLabel#maximumLabel, QLabel#warmLabel, QLabel#coolLabel, QLabel#greenLabel, QLabel#magentaLabel { color: %1; }"
		"QLabel#errorTitle { color: palette(window-text); font-size: 18px; font-weight: 600; }"
		"QLabel#effectNotice { color: %1; }"
		"QFrame#separator { color: palette(midlight); max-height: 1px; }"
		"QPushButton { color: palette(button-text); background: palette(button); border: 1px solid palette(midlight); border-radius: 8px; padding: %2px %3px; }"
		"QPushButton:hover { border-color: palette(mid); }"
		"QPushButton:checked { color: palette(bright-text); background: palette(alternate-base); }"
		"QPushButton:pressed { color: palette(highlighted-text); background: palette(highlight); }"
		"QPushButton:focus { border-color: palette(highlight); }"
		"QPushButton#decreaseButton, QPushButton#increaseButton { padding: 0; min-width: 30px; max-width: 30px; min-height: 30px; font-size: 18px; }"
		"QSlider::groove:horizontal { height: 4px; background: palette(midlight); border-radius: 2px; }"
		"QSlider::sub-page:horizontal { background: palette(highlight); border-radius: 2px; }"
		"QSlider::handle:horizontal { width: 14px; margin: -6px 0; background: palette(highlight); border: 1px solid palette(window); border-radius: 7px; }"
		"QSlider::handle:horizontal:hover, QSlider::handle:horizontal:focus { background: palette(window-text); }"
		"QSlider::sub-page:horizontal:disabled, QSlider::handle:horizontal:disabled { background: palette(mid); }"
		"QWidget:focus { outline: none; }"
		"QLabel:focus, QCheckBox:focus, QPushButton:focus, QSlider:focus, QMenu:focus { outline: none; }"
	).arg(m_theme.colors().color(QPalette::PlaceholderText).name(), QString::number(buttonPadY), QString::number(buttonPadX));
	m_ui->enableCheckBox->setAnimationFactor(m_theme.animationFactor());
	if (m_presetIndicator)
	{
		m_presetIndicator->setAnimationFactor(m_theme.animationFactor());
	}
	struct ColorToken
	{
		const char *name;
		QPalette::ColorRole role;
	};
	static constexpr std::array<ColorToken, 11> tokens{{
		{"window", QPalette::Window}, {"window-text", QPalette::WindowText},
		{"highlight", QPalette::Highlight}, {"midlight", QPalette::Midlight},
		{"button-text", QPalette::ButtonText}, {"button", QPalette::Button},
		{"mid", QPalette::Mid}, {"bright-text", QPalette::BrightText},
		{"alternate-base", QPalette::AlternateBase}, {"highlighted-text", QPalette::HighlightedText},
		{"text", QPalette::Text}
	}};
	std::size_t index = 0;
	for (; index < tokens.size(); ++index)
	{
		stylesheet.replace(QStringLiteral("palette(%1)").arg(QLatin1String(tokens[index].name)),
			m_theme.colors().color(tokens[index].role).name());
	}
	setStyleSheet(stylesheet);
	setPalette(m_theme.colors());
	m_ui->enableCheckBox->setPalette(m_theme.colors());
	m_ui->displaySelector->setPalette(m_theme.colors());
	m_ui->displaySelector->setAnimationFactor(m_theme.animationFactor());
	m_ui->temperatureValue->setPalette(m_theme.colors());
	m_ui->tintValue->setPalette(m_theme.colors());
	if (m_presetIndicator)
		m_presetIndicator->setColor(m_theme.colors().color(QPalette::Highlight));
	if (m_trayMenu)
		m_trayMenu->setPalette(m_theme.colors());
	if (m_trayPresetsMenu)
		m_trayPresetsMenu->setPalette(m_theme.colors());
}

void DigitalVibranceWindow::closeEvent(QCloseEvent *event)
{
	if (m_trayIcon && m_trayIcon->isVisible() && QSystemTrayIcon::isSystemTrayAvailable())
	{
		hide();
		event->ignore();
		return;
	}

	event->accept();
	qApp->quit();
}

// On Wayland a configure sent before the window grew can arrive afterwards and
// carry the old size. Qt applies it even to a fixed-size window, which would cut
// off the controls, so take the fitted height back.
void DigitalVibranceWindow::resizeEvent(QResizeEvent *event)
{
	QWidget::resizeEvent(event);
	if (minimumHeight() == maximumHeight() && height() != minimumHeight())
	{
		QTimer::singleShot(0, this, &DigitalVibranceWindow::fitToContents);
	}
}

void DigitalVibranceWindow::showWindow()
{
	showNormal();
	activateWindow();
	raise();
}

void DigitalVibranceWindow::setupTray()
{
	if (!QSystemTrayIcon::isSystemTrayAvailable())
		return;

	m_trayIcon = new(std::nothrow) QSystemTrayIcon(windowIcon(), this);
	if (!m_trayIcon)
		return;

	m_trayMenu = new(std::nothrow) QMenu(this);
	if (!m_trayMenu)
		return;

	m_trayMenu->setPalette(m_theme.colors());
	auto *const menu = m_trayMenu;
	menu->addAction(tr("Show Digital Vibrance"), this, &DigitalVibranceWindow::showWindow);
	menu->addSeparator();
	m_trayEnableAction = menu->addAction(tr("Enable effect"));
	if (m_trayEnableAction)
	{
		m_trayEnableAction->setCheckable(true);
		connect(m_trayEnableAction, &QAction::toggled, this, &DigitalVibranceWindow::setEffectEnabled);
	}
	m_trayPresetsMenu = menu->addMenu(tr("Presets"));
	if (m_trayPresetsMenu)
	{
		m_trayPresetsMenu->setPalette(m_theme.colors());
		std::size_t index = 0;
		for (; index < m_presets.size(); ++index)
		{
			m_trayPresetsMenu->addAction(m_presets[index]->text(), this, [this, index]()
			{
				setSaturation(presetValues[index]);
			});
		}
	}
	menu->addSeparator();
	menu->addAction(tr("Quit"), qApp, &QApplication::quit);
	m_trayIcon->setContextMenu(menu);
	connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason)
	{
		if (reason != QSystemTrayIcon::Trigger && reason != QSystemTrayIcon::DoubleClick)
			return;
		if (isVisible())
			hide();
		else
			showWindow();
	});
	m_trayIcon->show();
}

void DigitalVibranceWindow::refreshDisplays()
{
	auto *const selector = m_ui->displaySelector;
	const QString previous = selector->currentData().toString();
	const QSignalBlocker blocker(selector);
	selector->clear();
	selector->addItem(tr("Shared default"), QString());
	for (const QScreen *screen : QGuiApplication::screens())
	{
		const QString name = screen->name();
		if (!name.isEmpty() && selector->findData(name) < 0)
			selector->addItem(name, name);
	}
	// A disconnect must never silently retarget saturation adjustments to the shared default.
	if (!previous.isEmpty() && selector->findData(previous) < 0)
		selector->addItem(tr("%1 (disconnected)").arg(previous), previous);
	selector->setCurrentIndex(std::max(0, selector->findData(previous)));
	loadSelectedColors();
}

void DigitalVibranceWindow::loadSelectedColors()
{
	const KConfigGroup config(m_config, SaturationSettings::group);
	const KConfigGroup outputs = config.group(SaturationSettings::outputs);
	const QString output = m_ui->displaySelector->currentData().toString();
	const double fallback = SaturationSettings::defaultLevel(config);
	const KConfigGroup temperatures = config.group(SaturationSettings::temperature);
	const KConfigGroup tints = config.group(SaturationSettings::tint);
	const int temperature = output.isEmpty() ? 0 : SaturationSettings::readAdjustment(temperatures, output);
	const int tint = output.isEmpty() ? 0 : SaturationSettings::readAdjustment(tints, output);
	m_currentSaturation = output.isEmpty() ? fallback : SaturationSettings::readLevel(outputs, output, fallback);
	m_ui->whiteBalance->setEnabled(!output.isEmpty());
	m_ui->footerLabel->setText(output.isEmpty() ? tr("Select a display to adjust temperature and tint.")
		: tr("Neutral values are 100% saturation and 0 for temperature and tint."));
	const QSignalBlocker temperatureBlocker(m_ui->temperatureSlider);
	const QSignalBlocker tintBlocker(m_ui->tintSlider);
	const QSignalBlocker temperatureValueBlocker(m_ui->temperatureValue);
	const QSignalBlocker tintValueBlocker(m_ui->tintValue);
	const QSignalBlocker blocker(m_ui->vibranceSlider);
	m_ui->vibranceSlider->setValue(qRound(m_currentSaturation * 20.0));
	m_ui->temperatureSlider->setValue(temperature);
	m_ui->temperatureValue->setValue(temperature);
	m_ui->tintSlider->setValue(tint);
	m_ui->tintValue->setValue(tint);
	m_ui->useDefaultButton->setVisible(!output.isEmpty());
	m_ui->useDefaultButton->setEnabled(!output.isEmpty() && (outputs.hasKey(output)
		|| temperatures.hasKey(output) || tints.hasKey(output)));
	if (m_trayPresetsMenu)
		m_trayPresetsMenu->setTitle(tr("Presets — %1").arg(m_ui->displaySelector->currentText()));
	m_isEffectEnabled = config.readEntry("Enabled", true)
		&& KConfigGroup(m_config, QStringLiteral("Plugins")).readEntry(pluginKey, false);
	m_effectMonitor.setEffectEnabled(m_isEffectEnabled);
	updateUIState();
}

void DigitalVibranceWindow::setSaturation(int value)
{
	if (!m_effectMonitor.controlsAvailable())
		return;

	const QString output = m_ui->displaySelector->currentData().toString();
	KConfigGroup config(m_config, SaturationSettings::group);
	if (output.isEmpty())
		config.writeEntry(SaturationSettings::saturation, value / 20.0);
	else
		config.group(SaturationSettings::outputs).writeEntry(output, value / 20.0);
	applyColorChange();
}

void DigitalVibranceWindow::setAdjustment(const char *group, int value)
{
	const QString output = m_ui->displaySelector->currentData().toString();
	if (!m_effectMonitor.controlsAvailable() || output.isEmpty())
		return;

	KConfigGroup(m_config, SaturationSettings::group).group(group).writeEntry(output, value);
	applyColorChange();
}

void DigitalVibranceWindow::applyColorChange()
{
	m_config->sync();
	loadSelectedColors();
	if (m_isEffectEnabled)
		reconfigureEffect(false);
}

void DigitalVibranceWindow::setEffectEnabled(bool enabled)
{
	if (!m_effectMonitor.controlsAvailable() || m_isEffectEnabled == enabled)
		return;

	m_isEffectEnabled = enabled;
	KConfigGroup(m_config, SaturationSettings::group).writeEntry("Enabled", enabled);
	KConfigGroup(m_config, QStringLiteral("Plugins")).writeEntry(pluginKey, enabled);
	m_config->sync();
	reconfigureEffect(true);
	m_effectMonitor.setEffectEnabled(enabled);
	updateUIState();
}

// The window is as tall as what it shows, with one 28 px margin on every side
// measured to the ink: the title's cap top and the last line's baseline.
void DigitalVibranceWindow::fitToContents()
{
	if (!m_ui)
		return;

	constexpr int margin = 28;
	// Style sheet fonts apply on polish; measure every label with its real font.
	for (QWidget *child : findChildren<QWidget *>())
		child->ensurePolished();
	const QFontMetricsF title(m_ui->titleLabel->font());
	const QFontMetricsF footer(m_ui->footerLabel->font());
	const int top = margin - qRound(title.ascent() - title.capHeight());
	// The status badge sits on the title's baseline, not centred on the two-line header.
	const QFontMetricsF badge(m_ui->statusBadge->font());
	m_ui->headerLayout->setAlignment(m_ui->statusBadge, Qt::AlignTop);
	m_ui->statusBadge->setContentsMargins(0, qRound(title.ascent() - badge.ascent()), 0, 0);
	const int bottom = m_ui->controls->isHidden() ? margin : margin - qRound(footer.descent());
	layout()->setContentsMargins(margin, top, margin, bottom);
	layout()->activate();
	const int fittedHeight = hasHeightForWidth() ? heightForWidth(width()) : sizeHint().height();
	setFixedHeight(fittedHeight);
	// setFixedHeight() does nothing when the limits are unchanged, even if the
	// compositor has resized the window past them.
	resize(width(), fittedHeight);
}

void DigitalVibranceWindow::updateUIState()
{
	if (!m_ui)
		return;

	const bool available = m_effectMonitor.controlsAvailable();
	m_ui->controls->setVisible(available);
	m_ui->controls->setEnabled(available);
	m_ui->statusPanel->setVisible(!available);
	m_ui->retryEffectButton->setVisible(!available && m_effectMonitor.state() != EffectStatusMonitor::State::Checking);
	if (m_trayEnableAction)
	{
		const QSignalBlocker blocker(m_trayEnableAction);
		m_trayEnableAction->setEnabled(available);
		m_trayEnableAction->setChecked(m_isEffectEnabled);
	}
	if (m_trayPresetsMenu)
		m_trayPresetsMenu->setEnabled(available);
	{
		const QSignalBlocker blocker(m_ui->enableCheckBox);
		m_ui->enableCheckBox->setChecked(m_isEffectEnabled);
	}

	if (!available)
	{
		switch (m_effectMonitor.state())
		{
		case EffectStatusMonitor::State::Checking:
			m_ui->errorTitle->setText(tr("Checking the effect"));
			m_ui->effectNotice->setText(tr("Waiting for KWin to report the plugin status."));
			break;
		case EffectStatusMonitor::State::Missing:
			m_ui->errorTitle->setText(tr("Plugin not found"));
			m_ui->effectNotice->setText(tr("KWin cannot find the saturation plugin. Install it or rebuild and reinstall it for your current KWin version, then log out and back in."));
			break;
		case EffectStatusMonitor::State::Unsupported:
			m_ui->errorTitle->setText(tr("Plugin is not supported"));
			m_ui->effectNotice->setText(tr("KWin cannot use the saturation plugin. Check that OpenGL compositing is enabled. If this started after a KWin update, rebuild and reinstall the plugin, then log out and back in."));
			break;
		case EffectStatusMonitor::State::LoadFailed:
			m_ui->errorTitle->setText(tr("Plugin could not be loaded"));
			m_ui->effectNotice->setText(tr("The saturation plugin is not loaded in KWin. If KWin was updated, rebuild and reinstall the plugin, then log out and back in. Check again to retry loading."));
			break;
		default:
			m_ui->errorTitle->setText(tr("KWin is unavailable"));
			m_ui->effectNotice->setText(tr("Cannot contact KWin or read its effect status. A running KDE Plasma 6 session is required. Check again when KWin is available."));
			break;
		}
		m_ui->statusBadge->setText(m_effectMonitor.state() == EffectStatusMonitor::State::Checking ? tr("Checking…") : tr("Unavailable"));
	}
	else
	{
		m_ui->statusBadge->setText(m_isEffectEnabled ? tr("Connected") : tr("Paused"));
		m_ui->percentageLabel->setText(QStringLiteral("%1%").arg(static_cast<int>(std::round(m_currentSaturation * 100.0))));
		m_ui->descriptionLabel->setText(m_isEffectEnabled
			? tr("%1 × original saturation").arg(m_currentSaturation, 0, 'f', 2)
			: tr("Effect paused · original colors"));
		QPushButton *selected = nullptr;
		std::size_t index = 0;
		for (; index < m_presets.size(); ++index)
		{
			const bool checked = qFuzzyCompare(m_currentSaturation + 1.0, presetValues[index] / 20.0 + 1.0);
			m_presets[index]->setChecked(checked);
			if (checked)
				selected = m_presets[index];
		}
		m_presetIndicator->moveTo(selected);
	}
	if (m_trayIcon)
		m_trayIcon->setToolTip(tr("Digital Vibrance — %1").arg(m_ui->statusBadge->text()));
	// The visible panel and its texts set the height; refit once the layout has settled.
	QTimer::singleShot(0, this, &DigitalVibranceWindow::fitToContents);
}
