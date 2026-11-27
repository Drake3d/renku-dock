/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_SETTINGS_H
#define DOCK_SETTINGS_H


#include <Message.h>
#include <String.h>

#include <vector>


struct PinnedApp {
	BString	signature;
	BString	path;
};


class DockSettings {
public:
								DockSettings();

			status_t			Load();
			status_t			Save() const;

			int32				iconSize;
			int32				magnifiedSize;
			bool				magnify;
			bool				autoHide;
			std::vector<PinnedApp> pinned;

	static	const int32			kMinIconSize = 24;
	static	const int32			kMaxIconSize = 96;

private:
			void				_SetDefaults();
			void				_Sanitize();
};


#endif	// DOCK_SETTINGS_H
