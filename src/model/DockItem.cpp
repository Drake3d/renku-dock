/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockItem.h"

#include <algorithm>

#include <Bitmap.h>
#include <Catalog.h>
#include <FindDirectory.h>
#include <IconUtils.h>
#include <LocaleRoster.h>
#include <Mime.h>
#include <NodeInfo.h>
#include <Path.h>

#include "DockIcons.h"
#include "DockSettings.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DockItem"


int32 DockItem::sOwnIcon = DOCK_ICON_RISING_DOTS;


/*static*/ void
DockItem::SetOwnIcon(int32 icon)
{
	sOwnIcon = icon;
}


DockItem::DockItem(dock_item_kind kind)
	:
	id(0),
	recent(false),
	visibility(0.0f),
	targetVisibility(1.0f),
	bounceStart(0),
	bounceEnd(0),
	size(0.0f),
	center(0.0f),
	drawCenter(-1.0f),
	slotWidth(0.0f),
	fKind(kind),
	fIcon(NULL),
	fDarkIcon(NULL),
	fPinned(false),
	fWindowToken(-1)
{
	if (kind == DOCK_ITEM_TRASH) {
		BPath path;
		if (find_directory(B_TRASH_DIRECTORY, &path, true) == B_OK)
			get_ref_for_path(path.Path(), &fRef);
		fName = B_TRANSLATE("Trash");
		fPinned = true;
		ReloadIcon();
	}
}


DockItem::DockItem(const entry_ref& ref, const char* signature)
	:
	id(0),
	recent(false),
	visibility(0.0f),
	targetVisibility(1.0f),
	bounceStart(0),
	bounceEnd(0),
	size(0.0f),
	center(0.0f),
	drawCenter(-1.0f),
	slotWidth(0.0f),
	fKind(DOCK_ITEM_APP),
	fRef(ref),
	fSignature(signature),
	fIcon(NULL),
	fDarkIcon(NULL),
	fPinned(false),
	fWindowToken(-1)
{
	_SetName();
	ReloadIcon();
}


DockItem::DockItem(const entry_ref& appRef, const char* signature,
	team_id team, int32 windowToken, const char* title)
	:
	id(0),
	recent(false),
	visibility(0.0f),
	targetVisibility(1.0f),
	bounceStart(0),
	bounceEnd(0),
	size(0.0f),
	center(0.0f),
	drawCenter(-1.0f),
	slotWidth(0.0f),
	fKind(DOCK_ITEM_WINDOW),
	fRef(appRef),
	fSignature(signature),
	fName(title),
	fIcon(NULL),
	fDarkIcon(NULL),
	fPinned(false),
	fWindowToken(windowToken)
{
	fTeams.push_back(team);
	ReloadIcon();
}


DockItem::~DockItem()
{
	delete fIcon;
	delete fDarkIcon;
}


void
DockItem::ReloadIcon()
{
	if (fKind != DOCK_ITEM_APP && fKind != DOCK_ITEM_TRASH
		&& fKind != DOCK_ITEM_WINDOW)
		return;

	BBitmap* icon = new BBitmap(BRect(0, 0, kIconRenderSize - 1,
		kIconRenderSize - 1), B_RGBA32);
	if (icon->InitCheck() != B_OK) {
		delete icon;
		return;
	}

	const void* ownIcon;
	size_t ownIconSize;
	if ((fSignature.ICompare(kDockSignature) == 0
			|| fSignature.ICompare(kDockPreferencesSignature) == 0)
		&& dock_icon_data(sOwnIcon, &ownIcon, &ownIconSize) == B_OK
		&& BIconUtils::GetVectorIcon((const uint8*)ownIcon, ownIconSize, icon)
			== B_OK) {
		delete fIcon;
		fIcon = icon;
		delete fDarkIcon;
		fDarkIcon = NULL;
		return;
	}

	if (BNodeInfo::GetTrackerIcon(&fRef, icon, (icon_size)kIconRenderSize)
			!= B_OK) {
		// Fall back to the generic application icon.
		BMimeType genericApp(fKind == DOCK_ITEM_TRASH
			? "application/x-vnd.Be-directory" : B_APP_MIME_TYPE);
		if (genericApp.GetIcon(icon, (icon_size)kIconRenderSize) != B_OK) {
			delete icon;
			icon = NULL;
		}
	}

	delete fIcon;
	fIcon = icon;
	delete fDarkIcon;
	fDarkIcon = NULL;
}


const BBitmap*
DockItem::DarkIcon()
{
	if (fDarkIcon != NULL || fIcon == NULL)
		return fDarkIcon != NULL ? fDarkIcon : fIcon;

	fDarkIcon = new BBitmap(fIcon->Bounds(), B_RGBA32);
	if (fDarkIcon->InitCheck() != B_OK) {
		delete fDarkIcon;
		fDarkIcon = NULL;
		return fIcon;
	}

	const uint8* src = (const uint8*)fIcon->Bits();
	uint8* dst = (uint8*)fDarkIcon->Bits();
	int32 length = fIcon->BitsLength();
	for (int32 i = 0; i + 3 < length; i += 4) {
		dst[i + 0] = src[i + 0] * 3 / 5;
		dst[i + 1] = src[i + 1] * 3 / 5;
		dst[i + 2] = src[i + 2] * 3 / 5;
		dst[i + 3] = src[i + 3];
	}
	return fDarkIcon;
}


team_id
DockItem::FirstTeam() const
{
	return fTeams.empty() ? -1 : fTeams.front();
}


bool
DockItem::HasTeam(team_id team) const
{
	return std::find(fTeams.begin(), fTeams.end(), team) != fTeams.end();
}


void
DockItem::AddTeam(team_id team)
{
	if (!HasTeam(team))
		fTeams.push_back(team);
}


bool
DockItem::RemoveTeam(team_id team)
{
	std::vector<team_id>::iterator it
		= std::find(fTeams.begin(), fTeams.end(), team);
	if (it == fTeams.end())
		return false;

	fTeams.erase(it);
	return true;
}


bool
DockItem::Matches(const char* signature, const entry_ref* ref) const
{
	if (fKind != DOCK_ITEM_APP)
		return false;

	if (signature != NULL && signature[0] != '\0' && !fSignature.IsEmpty())
		return fSignature.ICompare(signature) == 0;

	return ref != NULL && *ref == fRef;
}


void
DockItem::_SetName()
{
	BString name;
	if (BLocaleRoster::Default()->GetLocalizedFileName(name, fRef) == B_OK
		&& !name.IsEmpty()) {
		fName = name;
	} else
		fName = fRef.name;
}
