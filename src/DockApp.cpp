/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include <Application.h>

#include "DockWindow.h"


extern const char* kDockSignature;
const char* kDockSignature = "application/x-vnd.Renku-Dock";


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
		if (message->what == B_SILENT_RELAUNCH && fWindow != NULL)
			fWindow->ShowSettings();
		else
			BApplication::MessageReceived(message);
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
