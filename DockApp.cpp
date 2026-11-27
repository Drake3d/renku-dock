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
		DockWindow* window = new DockWindow();
		window->Show();
	}
};


int
main()
{
	DockApp app;
	app.Run();
	return 0;
}
