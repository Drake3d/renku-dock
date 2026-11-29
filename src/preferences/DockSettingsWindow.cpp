/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockSettingsWindow.h"

#include <algorithm>

#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <SeparatorView.h>
#include <Slider.h>
#include <StringView.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DockSettingsWindow"


enum {
	kMsgPosition		= 'dsPo',
	kMsgSize			= 'dsSz',
	kMsgMagnification	= 'dsMg',
	kMsgAutoHide		= 'dsAh',
	kMsgDefaults		= 'dsDf'
};


static const uint32 kWindowFlags = B_NOT_RESIZABLE | B_NOT_ZOOMABLE
	| B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE;


DockSettingsWindow::DockSettingsWindow(BMessenger dock,
	const DockSettings& settings)
	:
	BWindow(BRect(0, 0, 360, 240), B_TRANSLATE("Dock settings"),
		B_TITLED_WINDOW, kWindowFlags),
	fDock(dock),
	fStandalone(false),
	fSettings(settings)
{
	_Init();
}


DockSettingsWindow::DockSettingsWindow()
	:
	BWindow(BRect(0, 0, 360, 240), B_TRANSLATE_SYSTEM_NAME("Dock"),
		B_TITLED_WINDOW, kWindowFlags),
	fStandalone(true)
{
	fSettings.Load();
	_Init();

	// Hear about changes made from the dock's own menu.
	BMessage watch(kMsgWatchSettings);
	watch.AddMessenger("target", BMessenger(this));
	BMessenger(kDockSignature).SendMessage(&watch);
}


bool
DockSettingsWindow::QuitRequested()
{
	if (fStandalone)
		be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
DockSettingsWindow::_Init()
{
	BPopUpMenu* positionMenu = new BPopUpMenu("position");
	struct { const char* label; int32 position; } kPositions[] = {
		{ B_TRANSLATE("Bottom"), DOCK_POSITION_BOTTOM },
		{ B_TRANSLATE("Left"), DOCK_POSITION_LEFT },
		{ B_TRANSLATE("Right"), DOCK_POSITION_RIGHT },
		{ B_TRANSLATE("Top"), DOCK_POSITION_TOP }
	};
	for (size_t i = 0; i < sizeof(kPositions) / sizeof(kPositions[0]); i++) {
		BMessage* message = new BMessage(kMsgPosition);
		message->AddInt32("position", kPositions[i].position);
		positionMenu->AddItem(new BMenuItem(kPositions[i].label, message));
	}
	fPositionField = new BMenuField("position",
		B_TRANSLATE("Position on screen:"), positionMenu);

	fSizeSlider = new BSlider("size", B_TRANSLATE("Icon size"),
		new BMessage(kMsgSize), DockSettings::kMinIconSize,
		DockSettings::kMaxIconSize, B_HORIZONTAL);
	fSizeSlider->SetLimitLabels(B_TRANSLATE("Small"), B_TRANSLATE("Large"));
	fSizeSlider->SetHashMarks(B_HASH_MARKS_BOTTOM);
	fSizeSlider->SetHashMarkCount(5);

	fMagnifySlider = new BSlider("magnification",
		B_TRANSLATE("Magnification"), new BMessage(kMsgMagnification), 0,
		DockSettings::kMaxMagnification, B_HORIZONTAL);
	fMagnifySlider->SetLimitLabels(B_TRANSLATE("None"), B_TRANSLATE("Max"));
	fMagnifySlider->SetHashMarks(B_HASH_MARKS_BOTTOM);
	fMagnifySlider->SetHashMarkCount(5);
	fMagnifySlider->SetKeyIncrementValue(5);

	fAutoHideBox = new BCheckBox("auto hide",
		B_TRANSLATE("Automatically hide and show the Dock"),
		new BMessage(kMsgAutoHide));

	fDefaultsButton = new BButton("defaults", B_TRANSLATE("Defaults"),
		new BMessage(kMsgDefaults));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fPositionField)
		.Add(fSizeSlider)
		.Add(fMagnifySlider)
		.Add(fAutoHideBox)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL)
			.Add(fDefaultsButton)
			.AddGlue()
		.End();

	_UpdateControls();
	CenterOnScreen();
}


void
DockSettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPosition:
			fSettings.position = message->GetInt32("position",
				DOCK_POSITION_BOTTOM);
			_SendSettings();
			break;

		case kMsgSize:
			fSettings.iconSize = fSizeSlider->Value();
			_SendSettings();
			break;

		case kMsgMagnification:
			fSettings.magnification = fMagnifySlider->Value();
			_SendSettings();
			break;

		case kMsgAutoHide:
			fSettings.autoHide = fAutoHideBox->Value() == B_CONTROL_ON;
			_SendSettings();
			break;

		case kMsgDefaults:
			fSettings.SetAppearanceDefaults();
			_UpdateControls();
			_SendSettings();
			break;

		case kMsgSettingsUpdated:
			// The dock changed something itself, from its menu.
			fSettings.UnarchiveAppearance(*message);
			_UpdateControls();
			break;

		case kMsgShowSettings:
			Activate();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
DockSettingsWindow::_UpdateControls()
{
	BMenu* menu = fPositionField->Menu();
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		if (item->Message()->GetInt32("position", -1) == fSettings.position)
			item->SetMarked(true);
	}

	fSizeSlider->SetValue(fSettings.iconSize);
	fMagnifySlider->SetValue(fSettings.magnification);
	fAutoHideBox->SetValue(fSettings.autoHide ? B_CONTROL_ON : B_CONTROL_OFF);
}


void
DockSettingsWindow::_SendSettings()
{
	BMessage message(kMsgApplySettings);
	fSettings.ArchiveAppearance(message);

	BMessenger dock = fDock;
	if (fStandalone)
		dock = BMessenger(kDockSignature);
	if (dock.SendMessage(&message) == B_OK)
		return;

	// The dock isn't running: it picks this up from the file when it starts.
	DockSettings settings;
	settings.Load();
	settings.UnarchiveAppearance(message);
	settings.Save();
}
