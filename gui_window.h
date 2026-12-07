/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "effect_status_monitor.h"
#include "application_theme.h"
#include "saturation_limits.h"

#include <KSharedConfig>
#include <QCoreApplication>
#include <QTimer>
#include <QWidget>
#include <array>
#include <memory>

class QAction;
class QCloseEvent;
class QMenu;
class QPushButton;
class QSystemTrayIcon;
namespace Ui
{
class SaturationWindow;
}

class DigitalVibranceWindow : public QWidget
{
	Q_DECLARE_TR_FUNCTIONS(DigitalVibranceWindow)

public:
	explicit DigitalVibranceWindow(QWidget *parent = nullptr);
	~DigitalVibranceWindow() override;

protected:
	void closeEvent(QCloseEvent *event) override;

private:
	void applyTheme();
	void setupTray();
	void showWindow();
	void setSaturation(int value);
	void setEffectEnabled(bool enabled);
	void applySettings(bool enabledChanged);
	void flushSettings();
	void persistPluginEnabled();
	void updateUIState();

	std::unique_ptr<Ui::SaturationWindow> m_ui;
	const KSharedConfig::Ptr m_config;
	EffectStatusMonitor m_effectMonitor;
	ApplicationTheme m_theme;
	QSystemTrayIcon *m_trayIcon = nullptr;
	QAction *m_trayEnableAction = nullptr;
	QMenu *m_trayMenu = nullptr;
	QMenu *m_trayPresetsMenu = nullptr;
	std::array<QPushButton *, 6> m_presets{};
	QTimer m_applyTimer;
	double m_currentSaturation = SaturationLimits::defaultValue;
	bool m_isEffectEnabled = true;
	bool m_applyPending = false;
	bool m_pendingEnabledChange = false;
};
