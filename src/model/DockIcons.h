/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_ICONS_H
#define DOCK_ICONS_H


#include <SupportDefs.h>


// The icons a user can pick for Dock and its preference panel. Both programs
// carry all of them as 'VICN' resources, drawn by
// resources/icons/make_icons.py.
enum dock_icon {
	DOCK_ICON_RISING_DOTS = 0,
	DOCK_ICON_APP_TILES,

	DOCK_ICON_COUNT
};


const char*		dock_icon_name(int32 icon);
status_t		dock_icon_data(int32 icon, const void** _data, size_t* _size);
					// from the running program's resources
status_t		apply_dock_icon(int32 icon);
					// sets it as the icon of Dock and its preference panel


#endif	// DOCK_ICONS_H
