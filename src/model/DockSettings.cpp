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

	UnarchiveAppearance(archive);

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
	ArchiveAppearance(archive);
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
DockSettings::ArchiveAppearance(BMessage& message) const
{
	message.RemoveName("icon size");
	message.RemoveName("magnified size");
	message.RemoveName("magnify");
	message.RemoveName("auto hide");
	message.RemoveName("position");
	message.AddInt32("icon size", iconSize);
	message.AddInt32("magnified size", magnifiedSize);
	message.AddBool("magnify", magnify);
	message.AddBool("auto hide", autoHide);
	message.AddInt32("position", position);
}


void
DockSettings::UnarchiveAppearance(const BMessage& message)
{
	message.FindInt32("icon size", &iconSize);
	message.FindInt32("magnified size", &magnifiedSize);
	message.FindBool("magnify", &magnify);
	message.FindBool("auto hide", &autoHide);
	message.FindInt32("position", &position);
	_Sanitize();
}


void
DockSettings::SetAppearanceDefaults()
{
	iconSize = 48;
	magnifiedSize = 80;
	magnify = true;
	autoHide = false;
	position = DOCK_POSITION_BOTTOM;
}


void
DockSettings::_SetDefaults()
{
	SetAppearanceDefaults();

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
	if (magnifiedSize > kMaxMagnifiedSize)
		magnifiedSize = kMaxMagnifiedSize;
	if (position < DOCK_POSITION_BOTTOM || position > DOCK_POSITION_TOP)
		position = DOCK_POSITION_BOTTOM;
}
