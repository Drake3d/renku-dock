/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockIcons.h"

#include <AppFileInfo.h>
#include <Application.h>
#include <File.h>
#include <Catalog.h>
#include <Resources.h>
#include <Roster.h>
#include <TypeConstants.h>

#include "DockSettings.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DockIcons"


static const int32 kFirstIconResource = 201;


const char*
dock_icon_name(int32 icon)
{
	switch (icon) {
		case DOCK_ICON_APP_TILES:
			return B_TRANSLATE("App tiles");
		default:
			return B_TRANSLATE("Rising dots");
	}
}


status_t
dock_icon_data(int32 icon, const void** _data, size_t* _size)
{
	if (icon < 0 || icon >= DOCK_ICON_COUNT)
		return B_BAD_VALUE;

	BResources* resources = BApplication::AppResources();
	if (resources == NULL)
		return B_ERROR;

	*_data = resources->LoadResource(B_VECTOR_ICON_TYPE,
		kFirstIconResource + icon, _size);
	return *_data != NULL ? B_OK : B_ENTRY_NOT_FOUND;
}


static status_t
find_program(const char* signature, entry_ref* ref)
{
	// a running copy first: that's the one the user sees
	app_info info;
	if (be_roster->GetAppInfo(signature, &info) == B_OK) {
		*ref = info.ref;
		return B_OK;
	}
	return be_roster->FindApp(signature, ref);
}


status_t
apply_dock_icon(int32 icon)
{
	const void* data;
	size_t size;
	status_t status = dock_icon_data(icon, &data, &size);
	if (status != B_OK)
		return status;

	const char* signatures[] = { kDockSignature, kDockPreferencesSignature };
	for (size_t i = 0; i < sizeof(signatures) / sizeof(signatures[0]); i++) {
		entry_ref ref;
		if (find_program(signatures[i], &ref) != B_OK)
			continue;
		// Both the icon attribute (what Tracker, Deskbar and the Preferences
		// menu show) and the icon resource: RenkuOS copies the resource
		// over the attribute when it first registers a program, which
		// would otherwise undo the choice. A read-only (packaged) copy
		// keeps its own icon.
		BFile file(&ref, B_READ_WRITE);
		BAppFileInfo info(&file);
		if (info.InitCheck() != B_OK)
			continue;
		info.SetInfoLocation(B_USE_BOTH_LOCATIONS);
		info.SetIcon((const uint8*)data, size);
	}
	return B_OK;
}
