/*
 * SPDX-FileCopyrightText: 2026 EfeDursun125
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include "effect_status_monitor.h"
#include "application_theme.h"

#include <KConfigWatcher>
#include <QPointer>
#include <QWidget>
#include <array>
#include <memory>

class QAction;
class QCloseEvent;
class QHideEvent;
class QMenu;
class QResizeEvent;
class QShowEvent;
class QPushButton;
class PresetIndicator;
class QSystemTrayIcon;
namespace Ui
{
class SaturationWindow;
}

class DigitalVibranceWindow : public QWidget
{
public:
	explicit DigitalVibranceWindow(QWidget *parent = nullptr);
	~DigitalVibranceWindow() override;

protected:
	void closeEvent(QCloseEvent *event) override;
	void resizeEvent(QResizeEvent *event) override;
	void showEvent(QShowEvent *event) override;
	void hideEvent(QHideEvent *event) override;

private:
	void applyTheme();
	void setupTray();
	void showWindow();
	void refreshDisplays();
	void loadSelectedLevel();
	void setSaturation(int value);
	void applyLevelChange();
	void setEffectEnabled(bool enabled);
	void updateUIState();
	void fitToContents();

	std::unique_ptr<Ui::SaturationWindow> m_ui;
	const KSharedConfig::Ptr m_config;
	const KConfigWatcher::Ptr m_configWatcher;
	EffectStatusMonitor m_effectMonitor;
	ApplicationTheme m_theme;
	QSystemTrayIcon *m_trayIcon = nullptr;
	QAction *m_trayEnableAction = nullptr;
	QMenu *m_trayMenu = nullptr;
	QMenu *m_trayPresetsMenu = nullptr;
	std::array<QPushButton *, 6> m_presets{};
	PresetIndicator *m_presetIndicator = nullptr;
	QPointer<QWidget> m_crossFade;
	double m_currentSaturation = 1.25;
	bool m_isEffectEnabled = true;
};
