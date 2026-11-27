/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_SETTINGS_H
#define DOCK_SETTINGS_H


#include <Message.h>
#include <String.h>

#include <vector>


enum dock_position {
	DOCK_POSITION_BOTTOM = 0,
	DOCK_POSITION_LEFT,
	DOCK_POSITION_RIGHT,
	DOCK_POSITION_TOP
};


struct PinnedApp {
	BString	signature;
	BString	path;
};


class DockSettings {
public:
								DockSettings();

			status_t			Load();
			status_t			Save() const;

			// Appearance only, for passing between the dock and the
			// settings window.
			void				ArchiveAppearance(BMessage& message) const;
			void				UnarchiveAppearance(const BMessage& message);
			void				SetAppearanceDefaults();

			int32				iconSize;
			int32				magnifiedSize;
			bool				magnify;
			bool				autoHide;
			int32				position;
			std::vector<PinnedApp> pinned;

	static	const int32			kMinIconSize = 24;
	static	const int32			kMaxIconSize = 96;
	static	const int32			kMaxMagnifiedSize = 128;

private:
			void				_SetDefaults();
			void				_Sanitize();
};


#endif	// DOCK_SETTINGS_H
