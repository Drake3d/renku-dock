/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_SETTINGS_WINDOW_H
#define DOCK_SETTINGS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "DockSettings.h"


class BButton;
class BCheckBox;
class BMenuField;
class BSlider;


enum {
	kMsgApplySettings	= 'dkSA',
		// to the dock: appearance fields as in DockSettings::Archive...()
	kMsgSettingsUpdated	= 'dkSU',
		// to the settings window: the dock's current appearance
	kMsgShowSettings	= 'dkSS'
		// open the settings window, or bring it to the front
};


class DockSettingsWindow : public BWindow {
public:
								DockSettingsWindow(BMessenger dock,
									const DockSettings& settings);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_UpdateControls();
			void				_SendSettings();

			BMessenger			fDock;
			DockSettings		fSettings;

			BMenuField*			fPositionField;
			BSlider*			fSizeSlider;
			BCheckBox*			fMagnifyBox;
			BSlider*			fMagnifySlider;
			BCheckBox*			fAutoHideBox;
			BButton*			fDefaultsButton;
};


#endif	// DOCK_SETTINGS_WINDOW_H
