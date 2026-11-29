/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockSettings.h"

#include <string.h>

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>


const char* kDockSignature = "application/x-vnd.Renku-Dock";
const char* kDockPreferencesSignature
	= "application/x-vnd.Renku-DockPreferences";

const char* kNoLoginStartFileName = "Dock - no start at login";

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


int32
DockSettings::MagnifiedSize() const
{
	if (kMaxMagnifiedSize <= iconSize)
		return iconSize;
	return iconSize + (kMaxMagnifiedSize - iconSize) * magnification
		/ kMaxMagnification;
}


/*static*/ bool
DockSettings::StartsAtLogin()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK
		|| path.Append(kNoLoginStartFileName) != B_OK)
		return true;
	return !BEntry(path.Path()).Exists();
}


/*static*/ status_t
DockSettings::SetStartsAtLogin(bool start)
{
	BPath path;
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path, true);
	if (status != B_OK)
		return status;

	BPath marker(path);
	marker.Append(kNoLoginStartFileName);
	if (start) {
		status = BEntry(marker.Path()).Remove();
		return status == B_ENTRY_NOT_FOUND ? B_OK : status;
	}

	BFile file(marker.Path(), B_WRITE_ONLY | B_CREATE_FILE);
	status = file.InitCheck();
	if (status != B_OK)
		return status;
	const char* text = "Dock doesn't start at login while this file exists.\n"
		"Turn \"Start Dock at login\" on in Dock's preferences to remove "
		"it.\n";
	file.Write(text, strlen(text));

	// Older installs started Dock with a link in the boot launch folder.
	BPath link(path);
	link.Append("boot/launch/Dock");
	BEntry entry(link.Path());
	if (entry.IsSymLink())
		entry.Remove();
	return B_OK;
}


void
DockSettings::ArchiveAppearance(BMessage& message) const
{
	message.RemoveName("icon size");
	message.RemoveName("magnification");
	message.RemoveName("auto hide");
	message.RemoveName("position");
	message.RemoveName("minimize into app");
	message.RemoveName("animate launch");
	message.RemoveName("show indicators");
	message.RemoveName("show recents");
	message.RemoveName("app icon");
	message.AddInt32("icon size", iconSize);
	message.AddInt32("magnification", magnification);
	message.AddBool("auto hide", autoHide);
	message.AddInt32("position", position);
	message.AddBool("minimize into app", minimizeIntoApp);
	message.AddBool("animate launch", animateLaunch);
	message.AddBool("show indicators", showIndicators);
	message.AddBool("show recents", showRecents);
	message.AddInt32("app icon", appIcon);
}


void
DockSettings::UnarchiveAppearance(const BMessage& message)
{
	// Get*() rather than Find*(): a missing field (a setting newer than the
	// file) keeps its current value instead of being cleared.
	iconSize = message.GetInt32("icon size", iconSize);
	if (message.HasInt32("magnification"))
		magnification = message.GetInt32("magnification", magnification);
	else if (message.HasBool("magnify") && !message.GetBool("magnify", true))
		magnification = 0;
	else if (message.HasInt32("magnified size")
		&& kMaxMagnifiedSize > iconSize) {
		// settings from before the magnification level
		magnification = (message.GetInt32("magnified size", iconSize)
			- iconSize) * kMaxMagnification / (kMaxMagnifiedSize - iconSize);
	}
	autoHide = message.GetBool("auto hide", autoHide);
	position = message.GetInt32("position", position);
	minimizeIntoApp = message.GetBool("minimize into app", minimizeIntoApp);
	animateLaunch = message.GetBool("animate launch", animateLaunch);
	showIndicators = message.GetBool("show indicators", showIndicators);
	showRecents = message.GetBool("show recents", showRecents);
	appIcon = message.GetInt32("app icon", appIcon);
	_Sanitize();
}


void
DockSettings::SetAppearanceDefaults()
{
	iconSize = 48;
	magnification = kDefaultMagnification;
	autoHide = false;
	position = DOCK_POSITION_BOTTOM;
	minimizeIntoApp = true;
	animateLaunch = true;
	showIndicators = true;
	showRecents = false;
	appIcon = 0;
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
	if (magnification < 0)
		magnification = 0;
	if (magnification > kMaxMagnification)
		magnification = kMaxMagnification;
	if (position < DOCK_POSITION_BOTTOM || position > DOCK_POSITION_TOP)
		position = DOCK_POSITION_BOTTOM;
	if (appIcon < 0 || appIcon > 1)
		appIcon = 0;
}
