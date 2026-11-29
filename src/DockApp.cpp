/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include <Application.h>

#include "DockSettings.h"
#include "DockSettingsWindow.h"
#include "DockWindow.h"




class DockApp : public BApplication {
public:
	DockApp()
		:
		BApplication(kDockSignature)
	{
	}

	virtual void ReadyToRun()
	{
		fWindow = new DockWindow();
		fWindow->Show();
	}

	virtual void MessageReceived(BMessage* message)
	{
		// Opening Dock again, from Tracker or a menu, shows its settings.
		switch (message->what) {
			case B_SILENT_RELAUNCH:
				if (fWindow != NULL)
					fWindow->ShowSettings();
				break;

			// from the Dock preference panel
			case kMsgApplySettings:
			case kMsgWatchSettings:
				if (fWindow != NULL)
					fWindow->ForwardToView(message);
				break;

			default:
				BApplication::MessageReceived(message);
				break;
		}
	}

private:
	DockWindow*	fWindow = NULL;
};


int
main()
{
	DockApp app;
	app.Run();
	return 0;
}
