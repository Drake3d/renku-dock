/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


// The Dock preference panel, listed under Preferences in the Deskbar menu.
// It shares its window with the dock's own "Dock settings…" and talks to the
// running dock, or edits the settings file when the dock isn't running.


#include <Application.h>

#include "DockSettings.h"
#include "DockSettingsWindow.h"


class DockPreferencesApp : public BApplication {
public:
	DockPreferencesApp()
		:
		BApplication(kDockPreferencesSignature),
		fWindow(NULL)
	{
	}

	virtual void ReadyToRun()
	{
		fWindow = new DockSettingsWindow();
		fWindow->Show();
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == B_SILENT_RELAUNCH && fWindow != NULL)
			fWindow->PostMessage(kMsgShowSettings);
		else
			BApplication::MessageReceived(message);
	}

private:
	DockSettingsWindow*	fWindow;
};


int
main()
{
	DockPreferencesApp app;
	app.Run();
	return 0;
}
