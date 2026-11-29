/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_WINDOW_H
#define DOCK_WINDOW_H


#include <Window.h>


class DockView;


class DockWindow : public BWindow {
public:
								DockWindow();

	virtual	bool				QuitRequested();
			void				ShowSettings();
			void				ForwardToView(BMessage* message);
	virtual	void				ScreenChanged(BRect frame, color_space mode);
	virtual	void				WorkspaceActivated(int32 workspace,
									bool active);

private:
			DockView*			fView;
};


#endif	// DOCK_WINDOW_H
