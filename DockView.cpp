/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "DockView.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include <Alert.h>
#include <AppFileInfo.h>
#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <GradientLinear.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <NodeInfo.h>
#include <NodeMonitor.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <Screen.h>
#include <Shape.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <Window.h>

#include <WindowInfo.h>

#include "DockItem.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Dock"


extern const char* kDockSignature;

static const char* kTrackerSignature = "application/x-vnd.Be-TRAK";
static const char* kDeskbarSignature = "application/x-vnd.Be-TSKB";

static const window_feel kWindowScreenFeel = window_feel(1026);

enum {
	kMsgAnimate			= 'dkAn',
	kMsgAutoHide		= 'dkAh',
	kMsgRecapture		= 'dkRc',
	kMsgRecaptureDone	= 'dkRd',
	kMsgOpenItem		= 'dkOp',
	kMsgTogglePin		= 'dkPn',
	kMsgShowInTracker	= 'dkSt',
	kMsgHideApp			= 'dkHd',
	kMsgQuitApp			= 'dkQt',
	kMsgActivateWindow	= 'dkAw',
	kMsgEmptyTrash		= 'dkEt',
	kMsgToggleMagnify	= 'dkMg',
	kMsgSetIconSize		= 'dkIs',
	kMsgToggleAutoHide	= 'dkAH',
	kMsgAbout			= 'dkAb'
};

// geometry, in pixels
static const float kBottomGap = 4.0f;
static const float kPaddingX = 8.0f;
static const float kSpacing = 8.0f;
static const float kPaddingTop = 6.0f;
static const float kPaddingBottom = 10.0f;
static const float kSeparatorWidth = 14.0f;
static const float kCornerRadius = 14.0f;
static const float kStripHeight = 2.0f;
static const float kLabelRoom = 40.0f;
static const float kDragThreshold = 5.0f;
static const float kDragRemoveDistance = 56.0f;
static const float kMagnifyRange = 3.0f;
	// in icon slots, to either side of the pointer

// timing, in microseconds
static const bigtime_t kFrameInterval = 16000;
static const bigtime_t kBouncePeriod = 560000;
static const bigtime_t kBounceTimeout = 10000000;
static const bigtime_t kAutoHideDelay = 700000;
static const bigtime_t kReorderEaseTime = 260000;


// #pragma mark - helpers


static bool
is_icon_item(const DockItem* item)
{
	return item->Kind() == DOCK_ITEM_APP || item->Kind() == DOCK_ITEM_TRASH;
}


static bool
window_should_be_listed(const client_window_info* info)
{
	return (info->feel == B_NORMAL_WINDOW_FEEL
			|| info->feel == kWindowScreenFeel)
		&& info->show_hide_level <= 0;
}


static int32
count_windows(team_id team)
{
	int32 count = 0;
	int32 tokenCount = 0;
	int32* tokens = get_token_list(team, &tokenCount);
	for (int32 i = 0; i < tokenCount; i++) {
		client_window_info* info = get_window_info(tokens[i]);
		if (info == NULL)
			continue;
		if (window_should_be_listed(info))
			count++;
		free(info);
	}
	free(tokens);
	return count;
}


static void
round_rect_shape(BShape& shape, BRect rect, float radius)
{
	// Control point distance for a cubic approximation of a quarter circle.
	const float k = radius * 0.5523f;
	float l = rect.left, t = rect.top, r = rect.right, b = rect.bottom;

	shape.MoveTo(BPoint(l + radius, t));
	shape.LineTo(BPoint(r - radius, t));
	BPoint c1[3] = { BPoint(r - radius + k, t), BPoint(r, t + radius - k),
		BPoint(r, t + radius) };
	shape.BezierTo(c1);
	shape.LineTo(BPoint(r, b - radius));
	BPoint c2[3] = { BPoint(r, b - radius + k), BPoint(r - radius + k, b),
		BPoint(r - radius, b) };
	shape.BezierTo(c2);
	shape.LineTo(BPoint(l + radius, b));
	BPoint c3[3] = { BPoint(l + radius - k, b), BPoint(l, b - radius + k),
		BPoint(l, b - radius) };
	shape.BezierTo(c3);
	shape.LineTo(BPoint(l, t + radius));
	BPoint c4[3] = { BPoint(l, t + radius - k), BPoint(l + radius - k, t),
		BPoint(l + radius, t) };
	shape.BezierTo(c4);
	shape.Close();
}


static void
box_blur(uint8* bits, int32 width, int32 height, int32 bpr, int32 radius)
{
	if (width <= 0 || height <= 0)
		return;

	int32 longest = std::max(width, height);
	uint8* line = new uint8[longest * 4];
	const int32 window = radius * 2 + 1;

	// horizontal pass
	for (int32 y = 0; y < height; y++) {
		uint8* row = bits + y * bpr;
		memcpy(line, row, width * 4);
		for (int32 c = 0; c < 3; c++) {
			int32 sum = 0;
			for (int32 i = -radius; i <= radius; i++)
				sum += line[std::min(std::max(i, (int32)0), width - 1) * 4 + c];
			for (int32 x = 0; x < width; x++) {
				row[x * 4 + c] = sum / window;
				int32 add = std::min(x + radius + 1, width - 1);
				int32 sub = std::max(x - radius, (int32)0);
				sum += line[add * 4 + c] - line[sub * 4 + c];
			}
		}
	}

	// vertical pass
	for (int32 x = 0; x < width; x++) {
		for (int32 y = 0; y < height; y++)
			memcpy(line + y * 4, bits + y * bpr + x * 4, 4);
		for (int32 c = 0; c < 3; c++) {
			int32 sum = 0;
			for (int32 i = -radius; i <= radius; i++)
				sum += line[std::min(std::max(i, (int32)0), height - 1) * 4 + c];
			for (int32 y = 0; y < height; y++) {
				bits[y * bpr + x * 4 + c] = sum / window;
				int32 add = std::min(y + radius + 1, height - 1);
				int32 sub = std::max(y - radius, (int32)0);
				sum += line[add * 4 + c] - line[sub * 4 + c];
			}
		}
	}

	delete[] line;
}


static bool
is_application(const entry_ref& ref)
{
	BNode node(&ref);
	BNodeInfo info(&node);
	char type[B_MIME_TYPE_LENGTH];
	return info.InitCheck() == B_OK && info.GetType(type) == B_OK
		&& strcasecmp(type, B_APP_MIME_TYPE) == 0;
}


static bool
all_refs_are_applications(const BMessage* message)
{
	if (message == NULL)
		return false;

	entry_ref ref;
	int32 i = 0;
	for (; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BEntry entry(&ref, true);
		entry_ref resolved;
		if (entry.GetRef(&resolved) != B_OK || !is_application(resolved))
			return false;
	}
	return i > 0;
}


static rgb_color
mix(rgb_color a, rgb_color b, float amount)
{
	rgb_color result;
	result.red = (uint8)(a.red + (b.red - a.red) * amount);
	result.green = (uint8)(a.green + (b.green - a.green) * amount);
	result.blue = (uint8)(a.blue + (b.blue - a.blue) * amount);
	result.alpha = (uint8)(a.alpha + (b.alpha - a.alpha) * amount);
	return result;
}


// #pragma mark - DockView


DockView::DockView()
	:
	BView(BRect(0, 0, 1, 1), "dock", B_FOLLOW_ALL, B_WILL_DRAW),
	fRunningSeparator(NULL),
	fTrashSeparator(NULL),
	fTrash(NULL),
	fPlaceholder(NULL),
	fNextId(1),
	fBackground(NULL),
	fBlurred(NULL),
	fBuffer(NULL),
	fBufferView(NULL),
	fAnimationRunner(NULL),
	fAutoHideRunner(NULL),
	fLastTick(0),
	fMouse(-1000, -1000),
	fHovering(false),
	fMagnify(0.0f),
	fHidden(false),
	fHideProgress(0.0f),
	fSmoothUntil(0),
	fLabelItem(NULL),
	fPressedItem(NULL),
	fDragging(false),
	fDragRemoves(false),
	fDropTarget(NULL),
	fMenuOpen(false)
{
	SetViewColor(B_TRANSPARENT_COLOR);
	fSettings.Load();
}


DockView::~DockView()
{
	delete fAnimationRunner;
	delete fAutoHideRunner;
	for (size_t i = 0; i < fItems.size(); i++)
		delete fItems[i];
	delete fBackground;
	delete fBlurred;
	delete fBuffer;
}


void
DockView::AttachedToWindow()
{
	fRunningSeparator = new DockItem(DOCK_ITEM_SEPARATOR);
	fTrashSeparator = new DockItem(DOCK_ITEM_SEPARATOR);
	fTrash = new DockItem(DOCK_ITEM_TRASH);
	fTrash->id = fNextId++;
	fItems.push_back(fRunningSeparator);
	fItems.push_back(fTrashSeparator);
	fItems.push_back(fTrash);

	_LoadPinnedItems();
	_AddRunningApps();
	_UpdateSeparators();

	// Startup items appear without animating in.
	for (size_t i = 0; i < fItems.size(); i++)
		fItems[i]->visibility = fItems[i]->targetVisibility;

	be_roster->StartWatching(BMessenger(this),
		B_REQUEST_LAUNCHED | B_REQUEST_QUIT);

	BEntry trashEntry(&fTrash->Ref());
	if (trashEntry.GetNodeRef(&fTrashNode) == B_OK)
		watch_node(&fTrashNode, B_WATCH_ATTR, BMessenger(this));

	_AllocateBuffers();
	// The window is still hidden, so the whole strip can be captured.
	_CaptureBackground(true);
	_UpdateFrame();
	_Layout();
	_ScheduleAutoHide();
}


void
DockView::DetachedFromWindow()
{
	be_roster->StopWatching(BMessenger(this));
	stop_watching(BMessenger(this));
}


void
DockView::Draw(BRect updateRect)
{
	if (fBuffer == NULL || !fBuffer->Lock())
		return;

	_Render(fBufferView);
	fBufferView->Sync();
	fBuffer->Unlock();

	SetDrawingMode(B_OP_COPY);
	DrawBitmap(fBuffer, Bounds(), Bounds());
}


void
DockView::MessageReceived(BMessage* message)
{
	if (message->WasDropped()) {
		_HandleDrop(message);
		return;
	}

	switch (message->what) {
		case kMsgAnimate:
			_Animate();
			break;

		case B_SOME_APP_LAUNCHED:
			_AppLaunched(message);
			break;

		case B_SOME_APP_QUIT:
			_AppQuit(message);
			break;

		case B_NODE_MONITOR:
			if (fTrash != NULL) {
				fTrash->ReloadIcon();
				Invalidate();
			}
			break;

		case kMsgAutoHide:
		{
			delete fAutoHideRunner;
			fAutoHideRunner = NULL;
			if (!fSettings.autoHide || fHovering || fDragging || fMenuOpen)
				break;

			// Don't hide while the pointer rests in the gap below the shelf.
			BPoint where;
			uint32 buttons;
			GetMouse(&where, &buttons, false);
			ConvertToScreen(&where);
			BRect zone = Window()->Frame();
			zone.bottom = fScreenFrame.bottom;
			if (zone.Contains(where)) {
				_ScheduleAutoHide();
				break;
			}

			fHidden = true;
			_StartAnimation();
			break;
		}

		case kMsgRecapture:
		{
			Window()->Hide();
			BMessage done(kMsgRecaptureDone);
			BMessageRunner::StartSending(BMessenger(this), &done, 120000, 1);
			break;
		}

		case kMsgRecaptureDone:
			_CaptureBackground(true);
			if (Window()->IsHidden())
				Window()->Show();
			_UpdateFrame();
			Invalidate();
			break;

		case kMsgOpenItem:
		{
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			if (item != NULL) {
				if (item->Kind() == DOCK_ITEM_TRASH)
					_OpenInTracker(item->Ref());
				else
					_LaunchItem(item);
			}
			break;
		}

		case kMsgTogglePin:
		{
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			if (item != NULL && item->IsApp())
				_SetPinned(item, !item->IsPinned());
			break;
		}

		case kMsgShowInTracker:
		{
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			BEntry entry;
			entry_ref parent;
			if (item != NULL && entry.SetTo(&item->Ref()) == B_OK
				&& entry.GetParent(&entry) == B_OK
				&& entry.GetRef(&parent) == B_OK) {
				_OpenInTracker(parent, &item->Ref());
			}
			break;
		}

		case kMsgHideApp:
		{
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			if (item != NULL)
				_HideItem(item);
			break;
		}

		case kMsgQuitApp:
		{
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			if (item != NULL)
				_QuitItem(item);
			break;
		}

		case kMsgActivateWindow:
		{
			int32 token;
			if (message->FindInt32("token", &token) != B_OK)
				break;
			DockItem* item = _ItemForId(message->GetInt32("id", 0));
			BRect zoom = item != NULL ? _ScreenRectFor(item) : BRect();
			do_window_action(token, B_BRING_TO_FRONT, zoom, item != NULL);
			break;
		}

		case kMsgEmptyTrash:
			_EmptyTrash();
			break;

		case kMsgToggleMagnify:
			fSettings.magnify = !fSettings.magnify;
			fSettings.Save();
			_AllocateBuffers();
			Looper()->PostMessage(kMsgRecapture, this);
			break;

		case kMsgSetIconSize:
		{
			int32 size;
			if (message->FindInt32("size", &size) != B_OK)
				break;
			fSettings.iconSize = size;
			fSettings.magnifiedSize = std::min((int32)128,
				(int32)roundf(size * 1.7f));
			fSettings.Save();
			_AllocateBuffers();
			Looper()->PostMessage(kMsgRecapture, this);
			break;
		}

		case kMsgToggleAutoHide:
			fSettings.autoHide = !fSettings.autoHide;
			fSettings.Save();
			if (!fSettings.autoHide)
				_Reveal();
			_ScheduleAutoHide();
			break;

		case kMsgAbout:
		{
			BAlert* alert = new BAlert(B_TRANSLATE("About Dock"),
				B_TRANSLATE("Dock\n\n"
					"Keeps your favorite applications and the ones you are "
					"running one click away.\n\n"
					"Drag an application here to keep it. Drag it up and "
					"away to remove it. Drop files on an icon to open them "
					"with that application."),
				B_TRANSLATE("OK"));
			alert->Go(NULL);
			break;
		}

		default:
			BView::MessageReceived(message);
			break;
	}
}


void
DockView::MouseDown(BPoint where)
{
	int32 buttons = B_PRIMARY_MOUSE_BUTTON;
	if (Window()->CurrentMessage() != NULL)
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);

	DockItem* item = _ItemAt(where, false);

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0
		|| (modifiers() & B_CONTROL_KEY) != 0) {
		_ShowContextMenu(item, where);
		return;
	}

	fPressedItem = item;
	fPressPoint = where;
	fDragging = false;
	fDragRemoves = false;
	SetMouseEventMask(B_POINTER_EVENTS,
		B_LOCK_WINDOW_FOCUS | B_NO_POINTER_HISTORY);
	Invalidate();
}


void
DockView::MouseUp(BPoint where)
{
	DockItem* item = fPressedItem;
	fPressedItem = NULL;

	if (fDragging) {
		fDragging = false;
		if (fDragRemoves)
			_SetPinned(item, false);
		else {
			item->targetVisibility = 1.0f;
			_SavePinned();
		}
		fDragRemoves = false;
		_UpdateSeparators();
		_UpdateHover(where);
		_StartAnimation();
		return;
	}

	if (item != NULL && item == _ItemAt(where, false))
		_ActivateItem(item);

	Invalidate();
}


void
DockView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	if (fHidden) {
		if (transit == B_ENTERED_VIEW || transit == B_INSIDE_VIEW)
			_Reveal();
		return;
	}

	if (fPressedItem != NULL) {
		fMouse = where;
		if (!fDragging && fPressedItem->IsApp()
			&& (fabs(where.x - fPressPoint.x) > kDragThreshold
				|| fabs(where.y - fPressPoint.y) > kDragThreshold)) {
			fDragging = true;
			fLabelItem = NULL;
		}

		if (fDragging) {
			DockItem* item = fPressedItem;
			fDragRemoves = item->IsPinned()
				&& where.y < fShelf.top - kDragRemoveDistance;
			item->targetVisibility = fDragRemoves ? 0.0f : 1.0f;

			if (!fDragRemoves) {
				float separator = fRunningSeparator->visibility > 0.01f
					? fRunningSeparator->drawCenter : fShelf.right;
				bool wantPinned = where.x < separator || !item->IsRunning();
				if (wantPinned) {
					item->SetPinned(true);
					int32 index = 0;
					int32 pinnedEnd = _PinnedEnd();
					for (int32 i = 0; i < pinnedEnd; i++) {
						if (fItems[i] != item
							&& fItems[i]->drawCenter < where.x)
							index++;
					}
					if (index != _IndexOf(item))
						_MoveItem(item, index);
				} else if (item->IsPinned()) {
					item->SetPinned(false);
					_MoveItem(item, _PinnedEnd() + 1);
				}
				_UpdateSeparators();
			}
			_StartAnimation();
			Invalidate();
			return;
		}
	}

	if (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW) {
		if (fPlaceholder != NULL) {
			fPlaceholder->targetVisibility = 0.0f;
			fPlaceholder = NULL;
		}
		fDropTarget = NULL;
		if (!fMenuOpen)
			_SetHovering(false);
		_StartAnimation();
		return;
	}

	_UpdateHover(where);
	where = fMouse;
		// the window may have grown, which moves the view's origin

	// Drag and drop from Tracker
	DockItem* dropTarget = NULL;
	bool wantsPlaceholder = false;
	if (dragMessage != NULL && fHovering) {
		DockItem* item = _ItemAt(where, true);
		if (item != NULL && item != fPlaceholder)
			dropTarget = item;
		else if (all_refs_are_applications(dragMessage))
			wantsPlaceholder = true;
		fLabelItem = dropTarget;
	}
	fDropTarget = dropTarget;

	if (wantsPlaceholder) {
		int32 index = _InsertIndexFor(where.x);
		if (fPlaceholder == NULL) {
			fPlaceholder = new DockItem(DOCK_ITEM_PLACEHOLDER);
			fPlaceholder->id = fNextId++;
			fItems.insert(fItems.begin() + index, fPlaceholder);
		} else if (_IndexOf(fPlaceholder) != index)
			_MoveItem(fPlaceholder, index);
		fPlaceholder->targetVisibility = 1.0f;
	} else if (fPlaceholder != NULL) {
		fPlaceholder->targetVisibility = 0.0f;
		fPlaceholder = NULL;
	}

	_StartAnimation();
}


void
DockView::ScreenChanged()
{
	_AllocateBuffers();
	Looper()->PostMessage(kMsgRecapture, this);
}


void
DockView::WorkspaceChanged()
{
	// Each workspace can have its own desktop background.
	Looper()->PostMessage(kMsgRecapture, this);
}


// #pragma mark - model


void
DockView::_LoadPinnedItems()
{
	for (size_t i = 0; i < fSettings.pinned.size(); i++) {
		const PinnedApp& pinned = fSettings.pinned[i];
		entry_ref ref;
		status_t status = B_ENTRY_NOT_FOUND;
		if (!pinned.signature.IsEmpty())
			status = be_roster->FindApp(pinned.signature.String(), &ref);
		if (status != B_OK && !pinned.path.IsEmpty())
			status = get_ref_for_path(pinned.path.String(), &ref);
		if (status != B_OK)
			continue;

		BString signature = pinned.signature;
		if (signature.IsEmpty()) {
			BFile file(&ref, B_READ_ONLY);
			BAppFileInfo info(&file);
			char buffer[B_MIME_TYPE_LENGTH];
			if (info.GetSignature(buffer) == B_OK)
				signature = buffer;
		}

		bool duplicate = false;
		for (size_t j = 0; j < fItems.size(); j++) {
			if (fItems[j]->Matches(signature.String(), &ref))
				duplicate = true;
		}
		if (!duplicate)
			_AddApp(ref, signature.String(), true);
	}
}


void
DockView::_AddRunningApps()
{
	BList teams;
	be_roster->GetAppList(&teams);
	for (int32 i = 0; i < teams.CountItems(); i++) {
		app_info info;
		team_id team = (team_id)(addr_t)teams.ItemAt(i);
		if (be_roster->GetRunningAppInfo(team, &info) == B_OK)
			_AddTeam(info);
	}
}


DockItem*
DockView::_AddApp(const entry_ref& ref, const char* signature, bool pinned,
	int32 index)
{
	DockItem* item = new DockItem(ref, signature);
	item->id = fNextId++;
	item->SetPinned(pinned);
	item->visibility = 0.0f;
	item->targetVisibility = 1.0f;

	if (index < 0)
		index = pinned ? _PinnedEnd() : _RunningEnd();
	fItems.insert(fItems.begin() + index, item);
	return item;
}


void
DockView::_AddTeam(const app_info& info)
{
	if ((info.flags & B_BACKGROUND_APP) != 0
		|| strcasecmp(info.signature, kDockSignature) == 0
		|| strcasecmp(info.signature, kDeskbarSignature) == 0)
		return;

	for (size_t i = 0; i < fItems.size(); i++) {
		DockItem* item = fItems[i];
		if (!item->Matches(info.signature, &info.ref))
			continue;

		item->AddTeam(info.team);
		if (item->bounceStart != 0 && item->bounceEnd == 0) {
			// Finish the hop in progress, but bounce at least once.
			bigtime_t elapsed = system_time() - item->bounceStart;
			int64 hops = std::max((int64)1,
				(int64)((elapsed + kBouncePeriod - 1) / kBouncePeriod));
			item->bounceEnd = item->bounceStart + hops * kBouncePeriod;
		}
		if (item->targetVisibility < 1.0f)
			item->targetVisibility = 1.0f;
		return;
	}

	DockItem* item = _AddApp(info.ref, info.signature, false);
	item->AddTeam(info.team);
}


void
DockView::_AppLaunched(BMessage* message)
{
	team_id team;
	if (message->FindInt32("be:team", &team) != B_OK)
		return;

	app_info info;
	if (be_roster->GetRunningAppInfo(team, &info) != B_OK) {
		// The app may already be gone again; fall back to the message.
		const char* signature;
		if (message->FindString("be:signature", &signature) != B_OK
			|| message->FindRef("be:ref", &info.ref) != B_OK)
			return;
		strlcpy(info.signature, signature, sizeof(info.signature));
		info.team = team;
		info.flags = message->GetInt32("be:flags", 0);
	}

	_AddTeam(info);
	_UpdateSeparators();
	_StartAnimation();
}


void
DockView::_AppQuit(BMessage* message)
{
	team_id team;
	if (message->FindInt32("be:team", &team) != B_OK)
		return;

	for (size_t i = 0; i < fItems.size(); i++) {
		DockItem* item = fItems[i];
		if (!item->RemoveTeam(team) || item->IsRunning())
			continue;

		item->bounceStart = 0;
		item->bounceEnd = 0;
		if (!item->IsPinned() && item != fPressedItem)
			item->targetVisibility = 0.0f;
	}

	_UpdateSeparators();
	_StartAnimation();
}


int32
DockView::_PinnedEnd() const
{
	return _IndexOf(fRunningSeparator);
}


int32
DockView::_RunningEnd() const
{
	return _IndexOf(fTrashSeparator);
}


void
DockView::_UpdateSeparators()
{
	bool hasPinned = false;
	bool hasRunning = false;
	int32 pinnedEnd = _PinnedEnd();
	int32 runningEnd = _RunningEnd();
	for (int32 i = 0; i < runningEnd; i++) {
		const DockItem* item = fItems[i];
		if (item->targetVisibility <= 0.0f
			|| item->Kind() == DOCK_ITEM_SEPARATOR)
			continue;
		if (i < pinnedEnd)
			hasPinned = true;
		else
			hasRunning = true;
	}

	fRunningSeparator->targetVisibility = hasPinned && hasRunning ? 1 : 0;
	fTrashSeparator->targetVisibility = hasPinned || hasRunning ? 1 : 0;
}


void
DockView::_SavePinned()
{
	fSettings.pinned.clear();
	int32 pinnedEnd = _PinnedEnd();
	for (int32 i = 0; i < pinnedEnd; i++) {
		DockItem* item = fItems[i];
		if (!item->IsApp() || !item->IsPinned()
			|| item->targetVisibility <= 0.0f)
			continue;

		PinnedApp entry;
		entry.signature = item->Signature();
		BPath path(&item->Ref());
		if (path.InitCheck() == B_OK)
			entry.path = path.Path();
		fSettings.pinned.push_back(entry);
	}
	fSettings.Save();
}


DockItem*
DockView::_ItemForId(int32 id) const
{
	for (size_t i = 0; i < fItems.size(); i++) {
		if (fItems[i]->id == id)
			return fItems[i];
	}
	return NULL;
}


int32
DockView::_IndexOf(const DockItem* item) const
{
	for (size_t i = 0; i < fItems.size(); i++) {
		if (fItems[i] == item)
			return (int32)i;
	}
	return -1;
}


void
DockView::_MoveItem(DockItem* item, int32 index)
{
	int32 current = _IndexOf(item);
	if (current < 0)
		return;

	fItems.erase(fItems.begin() + current);
	index = std::max((int32)0, std::min(index, (int32)fItems.size()));
	fItems.insert(fItems.begin() + index, item);
	fSmoothUntil = system_time() + kReorderEaseTime;
}


void
DockView::_SetPinned(DockItem* item, bool pinned)
{
	if (item == NULL || !item->IsApp())
		return;

	if (pinned) {
		item->SetPinned(true);
		if (_IndexOf(item) > _PinnedEnd())
			_MoveItem(item, _PinnedEnd());
		item->targetVisibility = 1.0f;
	} else {
		item->SetPinned(false);
		if (item->IsRunning()) {
			if (_IndexOf(item) < _PinnedEnd())
				_MoveItem(item, _PinnedEnd());
					// lands just after the separator once removed
			item->targetVisibility = 1.0f;
		} else
			item->targetVisibility = 0.0f;
	}

	_UpdateSeparators();
	_SavePinned();
	_StartAnimation();
}


// #pragma mark - actions


void
DockView::_ActivateItem(DockItem* item)
{
	if (item->Kind() == DOCK_ITEM_TRASH) {
		_OpenInTracker(item->Ref());
		return;
	}

	if (!item->IsRunning()) {
		_LaunchItem(item);
		return;
	}

	int32 windows = 0;
	for (size_t i = 0; i < item->Teams().size(); i++)
		windows += count_windows(item->Teams()[i]);

	if (windows == 0) {
		if (strcasecmp(item->Signature(), kTrackerSignature) == 0) {
			BPath home;
			entry_ref ref;
			if (find_directory(B_USER_DIRECTORY, &home) == B_OK
				&& get_ref_for_path(home.Path(), &ref) == B_OK)
				_OpenInTracker(ref);
		} else {
			// Lets single launch apps open a new window, as a relaunch
			// from Tracker would.
			be_roster->Launch(&item->Ref());
		}
		return;
	}

	BRect zoom = _ScreenRectFor(item);
	for (size_t i = 0; i < item->Teams().size(); i++)
		do_bring_to_front_team(zoom, item->Teams()[i], i == 0);
}


void
DockView::_LaunchItem(DockItem* item, BMessage* refs)
{
	if (item->IsRunning() && refs != NULL) {
		BMessenger messenger(NULL, item->FirstTeam());
		if (messenger.SendMessage(refs) == B_OK) {
			be_roster->ActivateApp(item->FirstTeam());
			return;
		}
	}

	status_t status = be_roster->Launch(&item->Ref(), refs);
	if (status == B_ALREADY_RUNNING) {
		if (item->IsRunning())
			be_roster->ActivateApp(item->FirstTeam());
		return;
	}

	if (status != B_OK) {
		BString text;
		text.SetToFormat(B_TRANSLATE("%s could not be opened:\n%s"),
			item->Name(), strerror(status));
		BAlert* alert = new BAlert(B_TRANSLATE("Dock"), text.String(),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_STOP_ALERT);
		alert->Go(NULL);
		return;
	}

	if (!item->IsRunning() && item->bounceStart == 0) {
		item->bounceStart = system_time();
		item->bounceEnd = 0;
		_UpdateFrame();
		_StartAnimation();
	}
}


void
DockView::_OpenInTracker(const entry_ref& ref, const entry_ref* select)
{
	BMessage message(B_REFS_RECEIVED);
	message.AddRef("refs", &ref);
	if (select != NULL) {
		BEntry entry(select);
		node_ref node;
		if (entry.GetNodeRef(&node) == B_OK) {
			message.AddData("nodeRefToSelect", B_RAW_TYPE, &node,
				sizeof(node_ref));
		}
	}

	BMessenger tracker(kTrackerSignature);
	if (tracker.SendMessage(&message) != B_OK)
		be_roster->Launch(&ref);
}


void
DockView::_QuitItem(DockItem* item)
{
	for (size_t i = 0; i < item->Teams().size(); i++) {
		BMessenger messenger(NULL, item->Teams()[i]);
		messenger.SendMessage(B_QUIT_REQUESTED);
	}
}


void
DockView::_HideItem(DockItem* item)
{
	BRect zoom = _ScreenRectFor(item);
	for (size_t i = 0; i < item->Teams().size(); i++)
		do_minimize_team(zoom, item->Teams()[i], i == 0);
}


void
DockView::_ShowContextMenu(DockItem* item, BPoint where)
{
	BPopUpMenu* menu = new BPopUpMenu("dock", false, false);
	menu->SetFont(be_plain_font);

	if (item != NULL && item->IsApp()) {
		// The app's windows, as in Deskbar
		bool addedWindows = false;
		for (size_t t = 0; t < item->Teams().size(); t++) {
			int32 tokenCount = 0;
			int32* tokens = get_token_list(item->Teams()[t], &tokenCount);
			for (int32 i = 0; i < tokenCount; i++) {
				client_window_info* info = get_window_info(tokens[i]);
				if (info == NULL)
					continue;
				if (window_should_be_listed(info) && info->name[0] != '\0') {
					BMessage* message = new BMessage(kMsgActivateWindow);
					message->AddInt32("id", item->id);
					message->AddInt32("token", info->server_token);
					BMenuItem* windowItem = new BMenuItem(info->name, message);
					windowItem->SetMarked(
						(info->workspaces & (1 << current_workspace())) == 0);
					menu->AddItem(windowItem);
					addedWindows = true;
				}
				free(info);
			}
			free(tokens);
		}
		if (addedWindows)
			menu->AddSeparatorItem();

		BMessage* message = new BMessage(kMsgTogglePin);
		message->AddInt32("id", item->id);
		BMenuItem* keep = new BMenuItem(B_TRANSLATE("Keep in Dock"), message);
		keep->SetMarked(item->IsPinned());
		menu->AddItem(keep);

		message = new BMessage(kMsgShowInTracker);
		message->AddInt32("id", item->id);
		menu->AddItem(new BMenuItem(B_TRANSLATE("Show in Tracker"), message));
		menu->AddSeparatorItem();

		if (item->IsRunning()) {
			message = new BMessage(kMsgHideApp);
			message->AddInt32("id", item->id);
			menu->AddItem(new BMenuItem(B_TRANSLATE("Hide"), message));

			message = new BMessage(kMsgQuitApp);
			message->AddInt32("id", item->id);
			menu->AddItem(new BMenuItem(B_TRANSLATE("Quit"), message));
		} else {
			message = new BMessage(kMsgOpenItem);
			message->AddInt32("id", item->id);
			menu->AddItem(new BMenuItem(B_TRANSLATE("Open"), message));
		}
	} else if (item != NULL && item->Kind() == DOCK_ITEM_TRASH) {
		BMessage* message = new BMessage(kMsgOpenItem);
		message->AddInt32("id", item->id);
		menu->AddItem(new BMenuItem(B_TRANSLATE("Open"), message));
		menu->AddSeparatorItem();
		menu->AddItem(new BMenuItem(B_TRANSLATE("Empty Trash"),
			new BMessage(kMsgEmptyTrash)));
	} else {
		BMenuItem* magnify = new BMenuItem(B_TRANSLATE("Magnification"),
			new BMessage(kMsgToggleMagnify));
		magnify->SetMarked(fSettings.magnify);
		menu->AddItem(magnify);

		BMenu* sizes = new BMenu(B_TRANSLATE("Icon size"));
		struct { const char* label; int32 size; } kSizes[] = {
			{ B_TRANSLATE("Small"), 32 },
			{ B_TRANSLATE("Medium"), 48 },
			{ B_TRANSLATE("Large"), 64 },
			{ B_TRANSLATE("Huge"), 80 }
		};
		for (size_t i = 0; i < sizeof(kSizes) / sizeof(kSizes[0]); i++) {
			BMessage* message = new BMessage(kMsgSetIconSize);
			message->AddInt32("size", kSizes[i].size);
			BMenuItem* sizeItem = new BMenuItem(kSizes[i].label, message);
			sizeItem->SetMarked(fSettings.iconSize == kSizes[i].size);
			sizes->AddItem(sizeItem);
		}
		sizes->SetTargetForItems(this);
		menu->AddItem(sizes);

		BMenuItem* autoHide = new BMenuItem(
			B_TRANSLATE("Automatically hide"),
			new BMessage(kMsgToggleAutoHide));
		autoHide->SetMarked(fSettings.autoHide);
		menu->AddItem(autoHide);

		menu->AddSeparatorItem();
		menu->AddItem(new BMenuItem(B_TRANSLATE("About Dock" B_UTF8_ELLIPSIS),
			new BMessage(kMsgAbout)));
		menu->AddItem(new BMenuItem(B_TRANSLATE("Quit Dock"),
			new BMessage(B_QUIT_REQUESTED), 0, 0));
		menu->ItemAt(menu->CountItems() - 1)->SetTarget(be_app);
	}

	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* menuItem = menu->ItemAt(i);
		if (menuItem->Message() != NULL
			&& menuItem->Message()->what != B_QUIT_REQUESTED)
			menuItem->SetTarget(this);
	}

	fMenuOpen = true;
	fLabelItem = NULL;
	Invalidate();

	// Open above the dock rather than over it.
	float menuWidth = 0;
	float menuHeight = 0;
	menu->GetPreferredSize(&menuWidth, &menuHeight);
	if (menuHeight <= 0)
		menuHeight = menu->CountItems() * (be_plain_font->Size() + 10);
	BPoint screenWhere(where.x, fShelf.top);
	if (item != NULL)
		screenWhere.x = item->drawCenter - floorf(menuWidth / 2);
	ConvertToScreen(&screenWhere);
	screenWhere.y -= menuHeight + 6;
	BRect clickRect(where.x - 4, where.y - 4, where.x + 4, where.y + 4);
	ConvertToScreen(&clickRect);

	// Synchronous, so the dock doesn't collapse under the open menu.
	BMenuItem* selected = menu->Go(screenWhere, false, true, clickRect);
	if (selected != NULL && selected->Message() != NULL)
		selected->Messenger().SendMessage(selected->Message());
	delete menu;

	fMenuOpen = false;
	BPoint mouse;
	uint32 buttons;
	GetMouse(&mouse, &buttons, false);
	if (!Bounds().Contains(mouse))
		_SetHovering(false);
	else
		_UpdateHover(mouse);
	_ScheduleAutoHide();
	_StartAnimation();
}


static status_t
move_to_trash(const entry_ref& ref)
{
	BEntry entry(&ref);
	BPath originalPath;
	if (entry.InitCheck() != B_OK || entry.GetPath(&originalPath) != B_OK)
		return B_BAD_VALUE;

	BVolume volume(ref.device);
	BPath trashPath;
	status_t status = find_directory(B_TRASH_DIRECTORY, &trashPath, true,
		&volume);
	if (status != B_OK)
		return status;

	BDirectory trash(trashPath.Path());
	BString name = ref.name;
	for (int32 i = 1; trash.Contains(name.String()); i++)
		name.SetToFormat("%s %" B_PRId32, ref.name, i);

	status = entry.MoveTo(&trash, name.String());
	if (status != B_OK)
		return status;

	// Lets Tracker restore it from the Trash.
	BNode node(&entry);
	BString original(originalPath.Path());
	node.WriteAttrString("_trk/original_path", &original);
	return B_OK;
}


void
DockView::_MoveToTrash(BMessage* refs)
{
	entry_ref ref;
	for (int32 i = 0; refs->FindRef("refs", i, &ref) == B_OK; i++)
		move_to_trash(ref);
}


static status_t
remove_recursively(BEntry& entry)
{
	if (entry.IsDirectory()) {
		BDirectory directory(&entry);
		BEntry child;
		while (directory.GetNextEntry(&child) == B_OK)
			remove_recursively(child);
	}
	return entry.Remove();
}


static status_t
empty_trash_thread(void*)
{
	BVolumeRoster roster;
	BVolume volume;
	while (roster.GetNextVolume(&volume) == B_OK) {
		if (volume.IsReadOnly() || !volume.IsPersistent())
			continue;

		BPath path;
		if (find_directory(B_TRASH_DIRECTORY, &path, false, &volume) != B_OK)
			continue;

		BDirectory trash(path.Path());
		BEntry entry;
		while (trash.GetNextEntry(&entry) == B_OK)
			remove_recursively(entry);
	}
	return B_OK;
}


void
DockView::_EmptyTrash()
{
	BAlert* alert = new BAlert(B_TRANSLATE("Empty Trash"),
		B_TRANSLATE("Are you sure you want to permanently delete the items "
			"in the Trash? This cannot be undone."),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Empty Trash"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() != 1)
		return;

	thread_id thread = spawn_thread(empty_trash_thread, "dock empty trash",
		B_LOW_PRIORITY, NULL);
	if (thread >= 0)
		resume_thread(thread);
}


void
DockView::_HandleDrop(BMessage* message)
{
	BPoint where = message->DropPoint();
	ConvertFromScreen(&where);

	DockItem* target = fDropTarget;
	DockItem* placeholder = fPlaceholder;
	fDropTarget = NULL;
	fPlaceholder = NULL;

	if (target != NULL) {
		if (target->Kind() == DOCK_ITEM_TRASH)
			_MoveToTrash(message);
		else if (target->IsApp()) {
			BMessage refs(B_REFS_RECEIVED);
			entry_ref ref;
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
				refs.AddRef("refs", &ref);
			_LaunchItem(target, &refs);
		}
	} else if (placeholder != NULL) {
		int32 index = _IndexOf(placeholder);
		bool first = true;
		entry_ref ref;
		for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
			BEntry entry(&ref, true);
			if (entry.GetRef(&ref) != B_OK || !is_application(ref))
				continue;

			BFile file(&ref, B_READ_ONLY);
			BAppFileInfo info(&file);
			char signature[B_MIME_TYPE_LENGTH] = "";
			info.GetSignature(signature);

			DockItem* existing = NULL;
			for (size_t j = 0; j < fItems.size(); j++) {
				if (fItems[j]->Matches(signature, &ref))
					existing = fItems[j];
			}

			DockItem* item = existing;
			if (item != NULL) {
				bool wasPinned = item->IsPinned();
				item->SetPinned(true);
				if (!wasPinned || _IndexOf(item) != index)
					_MoveItem(item, std::min(index, _PinnedEnd()));
				item->targetVisibility = 1.0f;
			} else {
				item = _AddApp(ref, signature, true,
					std::min(index, _PinnedEnd()));
				if (first)
					item->visibility = placeholder->visibility;
				// Pick up an instance that is already running.
				BList teams;
				be_roster->GetAppList(&teams);
				for (int32 t = 0; t < teams.CountItems(); t++) {
					app_info running;
					team_id team = (team_id)(addr_t)teams.ItemAt(t);
					if (be_roster->GetRunningAppInfo(team, &running) == B_OK
						&& running.ref == ref)
						item->AddTeam(team);
				}
			}
			first = false;
			index = _IndexOf(item) + 1;
		}
		// The placeholder already gave up its room to the new item.
		placeholder->visibility = 0.0f;
		placeholder->targetVisibility = 0.0f;
		_SavePinned();
	} else if (all_refs_are_applications(message)) {
		// Dropped somewhere without a placeholder having been shown.
		BMessage refs(*message);
		fPlaceholder = new DockItem(DOCK_ITEM_PLACEHOLDER);
		fPlaceholder->id = fNextId++;
		fItems.insert(fItems.begin() + _InsertIndexFor(where.x),
			fPlaceholder);
		_HandleDrop(&refs);
		return;
	}

	_UpdateSeparators();
	_UpdateHover(where);
	_StartAnimation();
}


// #pragma mark - geometry


float
DockView::_ShelfHeight() const
{
	return fSettings.iconSize + kPaddingTop + kPaddingBottom;
}


float
DockView::_Headroom() const
{
	float magnify = fSettings.magnify
		? fSettings.magnifiedSize - fSettings.iconSize : 0;
	float bounce = fSettings.iconSize * 0.5f;
	return ceilf(std::max(std::max(magnify, bounce),
		kDragRemoveDistance - fSettings.iconSize / 2.0f)) + kLabelRoom;
}


float
DockView::_SideRoom() const
{
	float magnify = fSettings.magnify
		? fSettings.magnifiedSize - fSettings.iconSize : 0;
	return ceilf(magnify * kMagnifyRange) + 60;
}


float
DockView::_BaseWidth() const
{
	float width = 0;
	for (size_t i = 0; i < fItems.size(); i++) {
		const DockItem* item = fItems[i];
		if (item->Kind() == DOCK_ITEM_SEPARATOR)
			width += kSeparatorWidth * item->visibility;
		else
			width += (fSettings.iconSize + kSpacing) * item->visibility;
	}
	return width + 2 * kPaddingX;
}


BRect
DockView::_ShelfRect() const
{
	return fShelf;
}


float
DockView::_BounceOffset(const DockItem* item, bigtime_t now) const
{
	if (item->bounceStart == 0)
		return 0;

	float phase = ((now - item->bounceStart) % kBouncePeriod)
		/ (float)kBouncePeriod;
	return fSettings.iconSize * 0.5f * 4 * phase * (1 - phase);
}


BRect
DockView::_IconRect(const DockItem* item) const
{
	float size = item->size * item->visibility;
	float bottom = fShelf.bottom - kPaddingBottom
		- _BounceOffset(item, system_time());
	return BRect(item->drawCenter - size / 2, bottom - size,
		item->drawCenter + size / 2, bottom);
}


void
DockView::_Layout()
{
	if (Window() == NULL)
		return;

	BRect bounds = Bounds();
	BRect frame = Window()->Frame();
	float base = fSettings.iconSize;
	float magnified = fSettings.magnify ? fSettings.magnifiedSize : base;
	float slot = base + kSpacing;
	float range = slot * kMagnifyRange;

	float baseWidth = _BaseWidth() - 2 * kPaddingX;
	float centerX = floorf((fScreenFrame.left + fScreenFrame.right) / 2)
		- frame.left;
	float left = centerX - baseWidth / 2;

	// sizes from the distance between each base slot and the pointer
	float x = left;
	float total = 0;
	for (size_t i = 0; i < fItems.size(); i++) {
		DockItem* item = fItems[i];
		if (item->Kind() == DOCK_ITEM_SEPARATOR) {
			item->size = 0;
			item->slotWidth = kSeparatorWidth * item->visibility;
		} else {
			float width = slot * item->visibility;
			float distance = fabs(x + width / 2 - fMouse.x);
			float g = 0;
			if (fMagnify > 0 && distance < range)
				g = (cosf(M_PI * distance / range) + 1) / 2;
			item->size = base + (magnified - base) * g * fMagnify;
			item->slotWidth = (item->size + kSpacing) * item->visibility;
		}
		x += item->Kind() == DOCK_ITEM_SEPARATOR
			? kSeparatorWidth * item->visibility : slot * item->visibility;
		total += item->slotWidth;
	}

	// Grow outwards, keeping the part under the pointer where it is.
	float fraction = 0.5f;
	if (baseWidth > 0) {
		fraction = std::min(1.0f,
			std::max(0.0f, (fMouse.x - left) / baseWidth));
	}
	float newLeft = left - (total - baseWidth) * fraction;

	bool smooth = system_time() < fSmoothUntil;
	x = newLeft;
	for (size_t i = 0; i < fItems.size(); i++) {
		DockItem* item = fItems[i];
		item->center = x + item->slotWidth / 2;
		if (!smooth || item->drawCenter < 0 || item == fPressedItem)
			item->drawCenter = item->center;
		else
			item->drawCenter += (item->center - item->drawCenter) * 0.35f;
		x += item->slotWidth;
	}

	float offset = fHideProgress * (_ShelfHeight() + kBottomGap);
	fShelf.Set(newLeft - kPaddingX, bounds.bottom - _ShelfHeight() + 1
		+ offset, newLeft + total + kPaddingX, bounds.bottom + offset);
}


DockItem*
DockView::_ItemAt(BPoint where, bool iconOnly) const
{
	if (where.y > fShelf.bottom + kBottomGap)
		return NULL;

	for (size_t i = 0; i < fItems.size(); i++) {
		DockItem* item = fItems[i];
		if (!is_icon_item(item) || item->visibility < 0.5f)
			continue;
		if (fabs(where.x - item->drawCenter) > item->slotWidth / 2)
			continue;

		BRect icon = _IconRect(item);
		float top = std::min(icon.top, fShelf.top);
		if (where.y < top - 2)
			return NULL;
		if (iconOnly && !icon.InsetByCopy(-kSpacing / 2, -4).Contains(where))
			return NULL;
		return item;
	}
	return NULL;
}


int32
DockView::_InsertIndexFor(float x) const
{
	int32 index = 0;
	int32 pinnedEnd = _PinnedEnd();
	for (int32 i = 0; i < pinnedEnd; i++) {
		if (fItems[i] != fPlaceholder && fItems[i]->drawCenter < x)
			index++;
	}
	return index;
}


BRect
DockView::_ScreenRectFor(const DockItem* item) const
{
	BRect rect = _IconRect(item);
	if (Window() != NULL)
		ConvertToScreen(&rect);
	return rect;
}


// #pragma mark - frame and background


bool
DockView::_NeedsHeadroom() const
{
	if (fHovering || fDragging || fMagnify > 0.002f || fPlaceholder != NULL
		|| fDropTarget != NULL)
		return true;

	for (size_t i = 0; i < fItems.size(); i++) {
		if (fItems[i]->bounceStart != 0)
			return true;
	}
	return false;
}


void
DockView::_UpdateFrame()
{
	BWindow* window = Window();
	if (window == NULL)
		return;

	BRect screen = fScreenFrame;
	float baseWidth = _BaseWidth();
	float centerX = floorf((screen.left + screen.right) / 2);
	float halfWidth = ceilf(baseWidth / 2);

	BRect frame;
	if (fHidden && fHideProgress >= 1.0f) {
		frame.Set(centerX - halfWidth, screen.bottom - kStripHeight + 1,
			centerX + halfWidth, screen.bottom);
	} else {
		bool expanded = _NeedsHeadroom();
		float side = expanded ? _SideRoom() : 0;
		float head = expanded ? _Headroom() : 0;
		frame.Set(centerX - halfWidth - side,
			screen.bottom - kBottomGap - _ShelfHeight() + 1 - head,
			centerX + halfWidth + side, screen.bottom - kBottomGap);
	}
	frame.left = std::max(frame.left, screen.left);
	frame.right = std::min(frame.right, screen.right);

	BRect current = window->Frame();
	if (frame == current)
		return;

	// Before the window grows upwards, refresh what's behind the new area.
	if (frame.top < current.top)
		_CaptureBackground(false);

	fMouse.x += current.left - frame.left;
	fMouse.y += current.top - frame.top;
	window->MoveTo(frame.LeftTop());
	window->ResizeTo(frame.Width(), frame.Height());
	_Layout();
	Invalidate();
}


void
DockView::_AllocateBuffers()
{
	BScreen screen(Window());
	fScreenFrame = screen.Frame();

	float height = ceilf(_ShelfHeight() + _Headroom() + kBottomGap);
	fBackgroundFrame.Set(fScreenFrame.left, fScreenFrame.bottom - height + 1,
		fScreenFrame.right, fScreenFrame.bottom);
	BRect bounds = fBackgroundFrame.OffsetToCopy(B_ORIGIN);

	delete fBackground;
	delete fBlurred;
	delete fBuffer;
	fBackground = new BBitmap(bounds, B_RGB32);
	fBlurred = new BBitmap(bounds, B_RGB32);
	fBuffer = new BBitmap(bounds, B_BITMAP_ACCEPTS_VIEWS, B_RGB32);
	fBufferView = new BView(bounds, "buffer", 0, B_WILL_DRAW);
	fBuffer->AddChild(fBufferView);

	// Until the first capture, show the desktop color.
	rgb_color desktop = screen.DesktopColor();
	uint32 pixel = (uint32)desktop.blue | ((uint32)desktop.green << 8)
		| ((uint32)desktop.red << 16) | 0xff000000;
	uint32* bits = (uint32*)fBackground->Bits();
	for (int32 i = 0; i < (int32)fBackground->BitsLength() / 4; i++)
		bits[i] = pixel;
	memcpy(fBlurred->Bits(), fBackground->Bits(), fBackground->BitsLength());
}


void
DockView::_CaptureBackground(bool everything)
{
	if (fBackground == NULL)
		return;

	BScreen screen(Window());
	BRect area = fBackgroundFrame;
	BBitmap* shot = NULL;
	if (screen.GetBitmap(&shot, false, &area) != B_OK || shot == NULL)
		return;

	if (shot->ColorSpace() != B_RGB32 && shot->ColorSpace() != B_RGBA32) {
		BBitmap* converted = new BBitmap(shot->Bounds(), B_RGB32);
		converted->ImportBits(shot);
		delete shot;
		shot = converted;
	}

	int32 width = std::min(shot->Bounds().IntegerWidth(),
		fBackground->Bounds().IntegerWidth()) + 1;
	int32 height = std::min(shot->Bounds().IntegerHeight(),
		fBackground->Bounds().IntegerHeight()) + 1;

	// Our own window is in the shot, so leave what's under it alone.
	BRect window = Window()->Frame();
	bool skipWindow = !everything && !Window()->IsHidden();
	int32 skipLeft = (int32)(window.left - area.left);
	int32 skipRight = (int32)(window.right - area.left);
	skipLeft = std::max((int32)0, std::min(skipLeft, width));
	skipRight = std::max((int32)-1, std::min(skipRight, width - 1));

	const uint8* src = (const uint8*)shot->Bits();
	uint8* dst = (uint8*)fBackground->Bits();
	int32 srcBpr = shot->BytesPerRow();
	int32 dstBpr = fBackground->BytesPerRow();
	for (int32 y = 0; y < height; y++) {
		float screenY = area.top + y;
		const uint8* srcRow = src + y * srcBpr;
		uint8* dstRow = dst + y * dstBpr;
		if (!skipWindow || screenY < window.top || screenY > window.bottom) {
			memcpy(dstRow, srcRow, width * 4);
			continue;
		}
		if (skipLeft > 0)
			memcpy(dstRow, srcRow, skipLeft * 4);
		if (skipRight + 1 < width) {
			memcpy(dstRow + (skipRight + 1) * 4, srcRow + (skipRight + 1) * 4,
				(width - skipRight - 1) * 4);
		}
	}

	delete shot;
	_BlurBackground();
}


void
DockView::_BlurBackground()
{
	memcpy(fBlurred->Bits(), fBackground->Bits(),
		std::min(fBlurred->BitsLength(), fBackground->BitsLength()));
	uint8* bits = (uint8*)fBlurred->Bits();
	int32 width = fBlurred->Bounds().IntegerWidth() + 1;
	int32 height = fBlurred->Bounds().IntegerHeight() + 1;
	int32 bpr = fBlurred->BytesPerRow();
	for (int32 pass = 0; pass < 3; pass++)
		box_blur(bits, width, height, bpr, 6);
}


// #pragma mark - animation


void
DockView::_StartAnimation()
{
	if (fAnimationRunner == NULL) {
		fLastTick = system_time();
		BMessage tick(kMsgAnimate);
		fAnimationRunner = new BMessageRunner(BMessenger(this), &tick,
			kFrameInterval);
	}
	_ScheduleAutoHide();
}


void
DockView::_Animate()
{
	bigtime_t now = system_time();
	float dt = std::min(0.05f, (now - fLastTick) / 1000000.0f);
	fLastTick = now;
	bool active = false;

	// magnification eases in and out
	float target = fHovering && fSettings.magnify && !fMenuOpen ? 1 : 0;
	if (fMagnify != target) {
		fMagnify += (target - fMagnify) * std::min(1.0f, dt * 14);
		if (fabs(fMagnify - target) < 0.004f)
			fMagnify = target;
		active = true;
	}

	// items fade their slots in and out
	for (size_t i = 0; i < fItems.size();) {
		DockItem* item = fItems[i];
		if (item->visibility != item->targetVisibility) {
			float step = dt * 5.5f;
			if (item->visibility < item->targetVisibility) {
				item->visibility = std::min(item->targetVisibility,
					item->visibility + step);
			} else {
				item->visibility = std::max(item->targetVisibility,
					item->visibility - step);
			}
			active = true;
		}

		bool gone = item->visibility <= 0 && item->targetVisibility <= 0
			&& item != fPressedItem && item != fPlaceholder
			&& ((item->IsApp() && !item->IsPinned() && !item->IsRunning())
				|| item->Kind() == DOCK_ITEM_PLACEHOLDER);
		if (gone) {
			if (fLabelItem == item)
				fLabelItem = NULL;
			if (fDropTarget == item)
				fDropTarget = NULL;
			fItems.erase(fItems.begin() + i);
			delete item;
			continue;
		}

		if (item->bounceStart != 0) {
			if (item->bounceEnd == 0
				&& now - item->bounceStart > kBounceTimeout) {
				int64 hops = (now - item->bounceStart) / kBouncePeriod + 1;
				item->bounceEnd = item->bounceStart + hops * kBouncePeriod;
			}
			if (item->bounceEnd != 0 && now >= item->bounceEnd) {
				item->bounceStart = 0;
				item->bounceEnd = 0;
			} else
				active = true;
		}
		i++;
	}

	if (now < fSmoothUntil)
		active = true;

	// auto-hide slides the shelf below the screen edge
	float hideTarget = fHidden ? 1 : 0;
	if (fHideProgress != hideTarget) {
		float step = dt * 6;
		fHideProgress = fHidden ? std::min(1.0f, fHideProgress + step)
			: std::max(0.0f, fHideProgress - step);
		active = true;
	}

	_UpdateFrame();
	_Layout();

	// The label follows the icon under the pointer as the layout settles.
	if (fHovering && !fDragging && !fMenuOpen && fDropTarget == NULL
		&& fPlaceholder == NULL)
		fLabelItem = _ItemAt(fMouse, false);
	Invalidate();

	if (!active && !fDragging) {
		delete fAnimationRunner;
		fAnimationRunner = NULL;
	}
}


void
DockView::_SetHovering(bool hovering)
{
	if (fHovering == hovering)
		return;

	fHovering = hovering;
	if (!hovering)
		fLabelItem = NULL;

	_UpdateFrame();
	_StartAnimation();
}


void
DockView::_UpdateHover(BPoint where)
{
	bool inside = false;
	if (where.x >= fShelf.left && where.x <= fShelf.right
		&& where.y <= fShelf.bottom + kBottomGap) {
		if (where.y >= fShelf.top)
			inside = true;
		else if (fHovering)
			inside = _ItemAt(where, false) != NULL;
	}

	fMouse = where;
	_SetHovering(inside || fDragging || fMenuOpen);
	// _SetHovering() may have moved the window; fMouse follows it.

	DockItem* label = NULL;
	if (fHovering && !fDragging && !fMenuOpen)
		label = _ItemAt(fMouse, false);
	if (label != fLabelItem) {
		fLabelItem = label;
		Invalidate();
	}

	_StartAnimation();
}


void
DockView::_ScheduleAutoHide()
{
	if (!fSettings.autoHide || fHovering || fDragging || fMenuOpen
		|| fHidden) {
		delete fAutoHideRunner;
		fAutoHideRunner = NULL;
		return;
	}

	if (fAutoHideRunner == NULL) {
		BMessage message(kMsgAutoHide);
		fAutoHideRunner = new BMessageRunner(BMessenger(this), &message,
			kAutoHideDelay, 1);
	}
}


void
DockView::_Reveal()
{
	if (!fHidden)
		return;

	fHidden = false;
	_UpdateFrame();
	_StartAnimation();
}


// #pragma mark - drawing


void
DockView::_Render(BView* view)
{
	BRect bounds = Bounds();
	BRect frame = Window()->Frame();

	view->SetDrawingMode(B_OP_COPY);
	BRect source = frame.OffsetByCopy(-fBackgroundFrame.left,
		-fBackgroundFrame.top);
	view->DrawBitmap(fBackground, source, bounds);

	if (fHidden && fHideProgress >= 1.0f)
		return;

	view->PushState();
	view->ClipToRect(bounds);
	_DrawShelf(view, fShelf);

	for (size_t i = 0; i < fItems.size(); i++) {
		if (fItems[i] != fPressedItem || !fDragging)
			_DrawItem(view, fItems[i]);
	}

	if (fDragging && fPressedItem != NULL) {
		// The dragged icon follows the pointer.
		DockItem* item = fPressedItem;
		const BBitmap* icon = item->Icon();
		float size = fSettings.iconSize;
		// Kept inside the window, which only extends so far above the shelf.
		float top = std::max(bounds.top + 2, fMouse.y - size / 2);
		BRect rect(fMouse.x - size / 2, top, fMouse.x + size / 2, top + size);
		if (icon != NULL) {
			if (fDragRemoves)
				view->BeginLayer(110);
			view->SetDrawingMode(B_OP_ALPHA);
			view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			view->DrawBitmap(icon, icon->Bounds(), rect,
				B_FILTER_BITMAP_BILINEAR);
			if (fDragRemoves)
				view->EndLayer();
		}
	} else if (fLabelItem != NULL
		&& (fMagnify > 0.3f || !fSettings.magnify)) {
		_DrawLabel(view, fLabelItem);
	}

	view->PopState();
}


void
DockView::_DrawShelf(BView* view, BRect shelf)
{
	rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
	bool dark = !panel.IsLight();

	BShape shape;
	round_rect_shape(shape, shelf, kCornerRadius);

	view->PushState();
	view->ClipToShape(&shape);

	// frosted glass: the blurred desktop, tinted with the panel color
	BRect source = shelf;
	ConvertToScreen(&source);
	source.OffsetBy(-fBackgroundFrame.left, -fBackgroundFrame.top);
	view->SetDrawingMode(B_OP_COPY);
	view->DrawBitmap(fBlurred, source, shelf);

	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	rgb_color top = mix(panel, dark ? make_color(0, 0, 0) : make_color(255,
		255, 255), 0.25f);
	top.alpha = dark ? 170 : 150;
	rgb_color bottom = panel;
	bottom.alpha = dark ? 200 : 185;
	BGradientLinear gradient(shelf.LeftTop(), shelf.LeftBottom());
	gradient.AddColor(top, 0);
	gradient.AddColor(bottom, 255);
	view->FillRect(shelf, gradient);
	view->PopState();

	// a light inner edge and a darker outline
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetPenSize(1.0f);
	view->SetHighColor(255, 255, 255, dark ? 36 : 120);
	view->StrokeRoundRect(shelf.InsetByCopy(1, 1), kCornerRadius - 1,
		kCornerRadius - 1);
	view->SetHighColor(0, 0, 0, dark ? 140 : 60);
	view->StrokeRoundRect(shelf, kCornerRadius, kCornerRadius);
}


void
DockView::_DrawItem(BView* view, DockItem* item)
{
	if (item->visibility <= 0)
		return;

	rgb_color text = ui_color(B_PANEL_TEXT_COLOR);

	if (item->Kind() == DOCK_ITEM_SEPARATOR) {
		text.alpha = (uint8)(90 * item->visibility);
		view->SetDrawingMode(B_OP_ALPHA);
		view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		view->SetHighColor(text);
		float x = floorf(item->drawCenter) + 0.5f;
		view->StrokeLine(BPoint(x, fShelf.top + 8),
			BPoint(x, fShelf.bottom - 8));
		return;
	}

	if (!is_icon_item(item))
		return;

	BRect rect = _IconRect(item);
	bool pressed = item == fPressedItem && !fDragging
		&& _ItemAt(fMouse, false) == item;
	const BBitmap* icon = pressed || item == fDropTarget
		? item->DarkIcon() : item->Icon();

	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	if (icon != NULL) {
		view->DrawBitmap(icon, icon->Bounds(), rect,
			B_FILTER_BITMAP_BILINEAR);
	} else {
		view->SetHighColor(text.red, text.green, text.blue, 80);
		view->FillRoundRect(rect.InsetByCopy(rect.Width() * 0.1f,
			rect.Height() * 0.1f), 6, 6);
	}

	if (item->IsRunning()) {
		text.alpha = (uint8)(220 * item->visibility);
		view->SetHighColor(text);
		view->FillEllipse(BPoint(item->drawCenter,
			fShelf.bottom - kPaddingBottom / 2), 2.2f, 2.2f);
	}
}


void
DockView::_DrawLabel(BView* view, DockItem* item)
{
	BFont font(be_plain_font);
	font.SetSize(std::max(12.0f, font.Size()));
	view->SetFont(&font);

	BString name = item->Name();
	font_height height;
	font.GetHeight(&height);
	float textWidth = std::min(view->StringWidth(name.String()), 360.0f);
	if (textWidth < view->StringWidth(name.String()))
		view->TruncateString(&name, B_TRUNCATE_END, textWidth);

	BRect icon = _IconRect(item);
	float labelHeight = ceilf(height.ascent + height.descent) + 8;
	BRect label(0, 0, ceilf(textWidth) + 20, labelHeight);
	label.OffsetTo(floorf(item->drawCenter - label.Width() / 2),
		floorf(icon.top - 10 - label.Height()));

	BRect bounds = Bounds();
	if (label.left < bounds.left + 2)
		label.OffsetBy(bounds.left + 2 - label.left, 0);
	if (label.right > bounds.right - 2)
		label.OffsetBy(bounds.right - 2 - label.right, 0);
	if (label.top < bounds.top + 1)
		label.OffsetBy(0, bounds.top + 1 - label.top);

	rgb_color background = ui_color(B_TOOL_TIP_BACKGROUND_COLOR);
	rgb_color text = ui_color(B_TOOL_TIP_TEXT_COLOR);
	background.alpha = 235;

	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->SetHighColor(background);
	view->FillRoundRect(label, 6, 6);

	// a small pointer towards the icon
	float tipX = std::min(std::max(item->drawCenter, label.left + 10),
		label.right - 10);
	BPoint tip[3] = { BPoint(tipX - 6, label.bottom),
		BPoint(tipX + 6, label.bottom), BPoint(tipX, label.bottom + 6) };
	view->FillPolygon(tip, 3);

	rgb_color edge = text;
	edge.alpha = 40;
	view->SetHighColor(edge);
	view->StrokeRoundRect(label, 6, 6);

	view->SetHighColor(text);
	view->SetLowColor(background);
	view->DrawString(name.String(), BPoint(label.left + 10,
		label.top + 4 + ceilf(height.ascent)));
}
