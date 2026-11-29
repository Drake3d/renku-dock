/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_SETTINGS_H
#define DOCK_SETTINGS_H


#include <Message.h>
#include <String.h>

#include <vector>


extern const char* kDockSignature;
extern const char* kDockPreferencesSignature;
extern const char* kNoLoginStartFileName;
	// in the user settings folder; see packaging/dock.launch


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

			// Whether Dock starts at login. Kept outside the settings file,
			// as a marker file that Dock's launch job checks for, so it
			// works without Dock running.
	static	bool				StartsAtLogin();
	static	status_t			SetStartsAtLogin(bool start);

			bool				Magnifies() const
									{ return magnification > 0; }
			int32				MagnifiedSize() const;
				// how big the icon under the pointer grows

			int32				iconSize;
			int32				magnification;
				// 0 (none) to 100 (kMaxMagnifiedSize)
			bool				autoHide;
			int32				position;
			bool				minimizeIntoApp;
				// off: minimized windows get their own tiles
			bool				animateLaunch;
				// bounce while an application opens
			bool				showIndicators;
				// dots under running applications
			bool				showRecents;
				// a section with recently used applications
			int32				appIcon;
				// a dock_icon, from DockIcons.h
			std::vector<PinnedApp> pinned;

	static	const int32			kMinIconSize = 24;
	static	const int32			kMaxIconSize = 96;
	static	const int32			kMaxMagnifiedSize = 192;
	static	const int32			kMaxMagnification = 100;
	static	const int32			kDefaultMagnification = 30;
	static	const int32			kMaxRecents = 3;

private:
			void				_SetDefaults();
			void				_Sanitize();
};


#endif	// DOCK_SETTINGS_H
