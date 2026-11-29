/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockWindow.h"

#include <Application.h>

#include "DockSettingsWindow.h"
#include "DockView.h"


DockWindow::DockWindow()
	:
	BWindow(BRect(0, 0, 100, 60), "Dock", B_NO_BORDER_WINDOW_LOOK,
		B_FLOATING_ALL_WINDOW_FEEL,
		B_NOT_MOVABLE | B_NOT_RESIZABLE | B_NOT_ZOOMABLE
			| B_NOT_MINIMIZABLE | B_NOT_CLOSABLE | B_AVOID_FOCUS
			| B_WILL_ACCEPT_FIRST_CLICK | B_ASYNCHRONOUS_CONTROLS
			| B_NOT_ANCHORED_ON_ACTIVATE | B_NO_WORKSPACE_ACTIVATION,
		B_ALL_WORKSPACES)
{
	fView = new DockView();
	fView->ResizeTo(Bounds().Width(), Bounds().Height());
	AddChild(fView);
}


bool
DockWindow::QuitRequested()
{
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
DockWindow::ShowSettings()
{
	PostMessage(kMsgShowSettings, fView);
}


void
DockWindow::ForwardToView(BMessage* message)
{
	PostMessage(message, fView);
}


void
DockWindow::ScreenChanged(BRect frame, color_space mode)
{
	fView->ScreenChanged();
}


void
DockWindow::WorkspaceActivated(int32 workspace, bool active)
{
	if (active)
		fView->WorkspaceChanged();
}
