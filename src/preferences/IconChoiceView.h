/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef ICON_CHOICE_VIEW_H
#define ICON_CHOICE_VIEW_H


#include <Control.h>
#include <String.h>

#include <vector>


class BBitmap;


// Picks one of a few icons, shown side by side with their names. Value() is
// the index of the chosen one; choosing invokes the control's message.
class IconChoiceView : public BControl {
public:
								IconChoiceView(const char* name,
									BMessage* message);
	virtual						~IconChoiceView();

			void				AddChoice(const char* label,
									const void* vectorIcon, size_t size);

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				SetValue(int32 value);

	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();

private:
			struct Choice {
				BString			label;
				BBitmap*		icon;
			};

			float				_IconSize() const;
			float				_CellWidth() const;
			float				_CellHeight() const;
			BRect				_CellFrame(int32 index) const;
			void				_Choose(int32 index);

			std::vector<Choice>	fChoices;
};


#endif	// ICON_CHOICE_VIEW_H
