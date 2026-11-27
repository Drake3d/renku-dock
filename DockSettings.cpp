/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockSettings.h"

#include <File.h>
#include <FindDirectory.h>
#include <Path.h>


static const char* kSettingsFileName = "Dock settings";

static const char* kDefaultApps[] = {
	"application/x-vnd.Be-TRAK",
	"application/x-vnd.Haiku-WebPositive",
	"application/x-vnd.Be-MAIL",
	"application/x-vnd.Be-PEPL",
	"application/x-vnd.Haiku-MediaPlayer",
	"application/x-vnd.Haiku-ShowImage",
	"application/x-vnd.Haiku-StyledEdit",
	"application/x-vnd.Haiku-Terminal",
	"application/x-vnd.Haiku-HaikuDepot",
	NULL
};


static status_t
settings_path(BPath& path)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	if (status != B_OK)
		return status;
	return path.Append(kSettingsFileName);
}


DockSettings::DockSettings()
{
	_SetDefaults();
}


status_t
DockSettings::Load()
{
	BPath path;
	status_t status = settings_path(path);
	if (status != B_OK)
		return status;

	BFile file(path.Path(), B_READ_ONLY);
	status = file.InitCheck();
	if (status != B_OK)
		return status;

	BMessage archive;
	status = archive.Unflatten(&file);
	if (status != B_OK)
		return status;

	archive.FindInt32("icon size", &iconSize);
	archive.FindInt32("magnified size", &magnifiedSize);
	archive.FindBool("magnify", &magnify);
	archive.FindBool("auto hide", &autoHide);

	BMessage app;
	if (archive.FindMessage("app", 0, &app) == B_OK) {
		// Only replace the defaults when the file lists apps, so an
		// older or hand-edited file doesn't leave an empty dock.
		pinned.clear();
		for (int32 i = 0; archive.FindMessage("app", i, &app) == B_OK; i++) {
			PinnedApp entry;
			app.FindString("signature", &entry.signature);
			app.FindString("path", &entry.path);
			if (!entry.signature.IsEmpty() || !entry.path.IsEmpty())
				pinned.push_back(entry);
		}
	} else if (archive.FindBool("empty")) {
		pinned.clear();
	}

	_Sanitize();
	return B_OK;
}


status_t
DockSettings::Save() const
{
	BPath path;
	status_t status = settings_path(path);
	if (status != B_OK)
		return status;

	BMessage archive('DkSt');
	archive.AddInt32("icon size", iconSize);
	archive.AddInt32("magnified size", magnifiedSize);
	archive.AddBool("magnify", magnify);
	archive.AddBool("auto hide", autoHide);
	if (pinned.empty())
		archive.AddBool("empty", true);

	for (size_t i = 0; i < pinned.size(); i++) {
		BMessage app;
		if (!pinned[i].signature.IsEmpty())
			app.AddString("signature", pinned[i].signature);
		if (!pinned[i].path.IsEmpty())
			app.AddString("path", pinned[i].path);
		archive.AddMessage("app", &app);
	}

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = file.InitCheck();
	if (status != B_OK)
		return status;

	return archive.Flatten(&file);
}


void
DockSettings::_SetDefaults()
{
	iconSize = 48;
	magnifiedSize = 80;
	magnify = true;
	autoHide = false;

	pinned.clear();
	for (int32 i = 0; kDefaultApps[i] != NULL; i++) {
		PinnedApp entry;
		entry.signature = kDefaultApps[i];
		pinned.push_back(entry);
	}
}


void
DockSettings::_Sanitize()
{
	if (iconSize < kMinIconSize)
		iconSize = kMinIconSize;
	if (iconSize > kMaxIconSize)
		iconSize = kMaxIconSize;
	if (magnifiedSize < iconSize)
		magnifiedSize = iconSize;
	if (magnifiedSize > 128)
		magnifiedSize = 128;
}
