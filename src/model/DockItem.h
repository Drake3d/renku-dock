/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef DOCK_ITEM_H
#define DOCK_ITEM_H


#include <Entry.h>
#include <OS.h>
#include <String.h>

#include <vector>


class BBitmap;


enum dock_item_kind {
	DOCK_ITEM_APP,
	DOCK_ITEM_SEPARATOR,
	DOCK_ITEM_TRASH,
	DOCK_ITEM_WINDOW,
		// a minimized window, when they don't go into their app's icon
	DOCK_ITEM_PLACEHOLDER
};


// Icons are rendered once at this size and scaled down when drawn, so
// magnification stays sharp.
static const int32 kIconRenderSize = 192;


class DockItem {
public:
								DockItem(dock_item_kind kind);
								DockItem(const entry_ref& ref,
									const char* signature);
								DockItem(const entry_ref& appRef,
									const char* signature, team_id team,
									int32 windowToken, const char* title);
									// a minimized window
								~DockItem();

			dock_item_kind		Kind() const { return fKind; }
			bool				IsApp() const
									{ return fKind == DOCK_ITEM_APP; }

			const entry_ref&	Ref() const { return fRef; }
			const char*			Signature() const
									{ return fSignature.String(); }
			const char*			Name() const { return fName.String(); }
			const BBitmap*		Icon() const { return fIcon; }
			const BBitmap*		DarkIcon();
				// darkened copy, for pressed and drop target states
			void				ReloadIcon();

	// Dock and its preference panel show the icon picked in the
	// preferences, also where their files can't be changed (a package).
	static	void				SetOwnIcon(int32 icon);

			int32				WindowToken() const { return fWindowToken; }

			bool				IsPinned() const { return fPinned; }
			void				SetPinned(bool pinned) { fPinned = pinned; }

			bool				IsRunning() const { return !fTeams.empty(); }
			const std::vector<team_id>& Teams() const { return fTeams; }
			team_id				FirstTeam() const;
			bool				HasTeam(team_id team) const;
			void				AddTeam(team_id team);
			bool				RemoveTeam(team_id team);

			bool				Matches(const char* signature,
									const entry_ref* ref) const;

	// Animation and layout state, owned by DockView.
			int32				id;
			bool				recent;
				// in the recent applications section
			float				visibility;
				// 0..1, how much of its slot the item takes up
			float				targetVisibility;
			bigtime_t			bounceStart;
				// non-zero while the launch bounce runs
			bigtime_t			bounceEnd;
				// when the bounce is due to stop, 0 if not decided yet
			float				size;
			float				center;
			float				drawCenter;
				// eased towards center while items are reordered
			float				slotWidth;

private:
			void				_SetName();

			dock_item_kind		fKind;
			entry_ref			fRef;
			BString				fSignature;
			BString				fName;
			BBitmap*			fIcon;
			BBitmap*			fDarkIcon;
			bool				fPinned;
			int32				fWindowToken;

	static	int32				sOwnIcon;
			std::vector<team_id> fTeams;
};


#endif	// DOCK_ITEM_H
