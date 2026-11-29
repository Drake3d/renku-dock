/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "IconChoiceView.h"

#include <math.h>

#include <algorithm>

#include <Bitmap.h>
#include <IconUtils.h>
#include <LayoutUtils.h>


static const float kCellPadding = 8.0f;
static const float kCellSpacing = 6.0f;


IconChoiceView::IconChoiceView(const char* name, BMessage* message)
	:
	BControl(name, NULL, message, B_WILL_DRAW | B_NAVIGABLE)
{
}


IconChoiceView::~IconChoiceView()
{
	for (size_t i = 0; i < fChoices.size(); i++)
		delete fChoices[i].icon;
}


void
IconChoiceView::AddChoice(const char* label, const void* vectorIcon,
	size_t size)
{
	Choice choice;
	choice.label = label;
	float iconSize = _IconSize();
	choice.icon = new BBitmap(BRect(0, 0, iconSize - 1, iconSize - 1),
		B_RGBA32);
	if (vectorIcon == NULL || BIconUtils::GetVectorIcon(
			(const uint8*)vectorIcon, size, choice.icon) != B_OK) {
		delete choice.icon;
		choice.icon = NULL;
	}
	fChoices.push_back(choice);
	InvalidateLayout();
}


void
IconChoiceView::AttachedToWindow()
{
	BControl::AttachedToWindow();
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetLowUIColor(B_PANEL_BACKGROUND_COLOR);
}


void
IconChoiceView::Draw(BRect updateRect)
{
	font_height height;
	GetFontHeight(&height);
	float iconSize = _IconSize();

	for (int32 i = 0; i < (int32)fChoices.size(); i++) {
		BRect cell = _CellFrame(i);
		bool chosen = i == Value();

		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		if (chosen) {
			rgb_color highlight = ui_color(B_CONTROL_HIGHLIGHT_COLOR);
			highlight.alpha = 70;
			SetHighColor(highlight);
			FillRoundRect(cell, 6, 6);
			highlight.alpha = 200;
			SetHighColor(highlight);
			StrokeRoundRect(cell, 6, 6);
		}
		if (chosen && IsFocus()) {
			SetHighUIColor(B_KEYBOARD_NAVIGATION_COLOR);
			StrokeRoundRect(cell.InsetByCopy(-1, -1), 7, 7);
		}

		const BBitmap* icon = fChoices[i].icon;
		if (icon != NULL) {
			BPoint where(floorf(cell.left + (cell.Width() - iconSize) / 2),
				cell.top + kCellPadding);
			DrawBitmap(icon, where);
		}

		SetDrawingMode(B_OP_OVER);
		SetHighUIColor(B_PANEL_TEXT_COLOR);
		const char* label = fChoices[i].label.String();
		DrawString(label, BPoint(
			floorf(cell.left + (cell.Width() - StringWidth(label)) / 2),
			cell.top + kCellPadding + iconSize + 4 + ceilf(height.ascent)));
	}
}


void
IconChoiceView::MouseDown(BPoint where)
{
	for (int32 i = 0; i < (int32)fChoices.size(); i++) {
		if (_CellFrame(i).Contains(where)) {
			_Choose(i);
			break;
		}
	}
	if (IsEnabled() && !IsFocus())
		MakeFocus(true);
}


void
IconChoiceView::KeyDown(const char* bytes, int32 numBytes)
{
	switch (bytes[0]) {
		case B_LEFT_ARROW:
			_Choose(std::max((int32)0, Value() - 1));
			break;
		case B_RIGHT_ARROW:
			_Choose(std::min((int32)fChoices.size() - 1, Value() + 1));
			break;
		default:
			BControl::KeyDown(bytes, numBytes);
			break;
	}
}


void
IconChoiceView::SetValue(int32 value)
{
	BControl::SetValue(value);
	Invalidate();
}


BSize
IconChoiceView::MinSize()
{
	float count = std::max((size_t)1, fChoices.size());
	return BLayoutUtils::ComposeSize(ExplicitMinSize(),
		BSize(count * _CellWidth() + (count - 1) * kCellSpacing + 2,
			_CellHeight() + 2));
}


BSize
IconChoiceView::MaxSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMaxSize(), MinSize());
}


BSize
IconChoiceView::PreferredSize()
{
	return BLayoutUtils::ComposeSize(ExplicitPreferredSize(), MinSize());
}


float
IconChoiceView::_IconSize() const
{
	return roundf(be_plain_font->Size() * 4);
}


float
IconChoiceView::_CellWidth() const
{
	float width = _IconSize();
	for (size_t i = 0; i < fChoices.size(); i++)
		width = std::max(width, StringWidth(fChoices[i].label.String()));
	return ceilf(width) + 2 * kCellPadding;
}


float
IconChoiceView::_CellHeight() const
{
	font_height height;
	be_plain_font->GetHeight(&height);
	return ceilf(2 * kCellPadding + _IconSize() + 4 + height.ascent
		+ height.descent);
}


BRect
IconChoiceView::_CellFrame(int32 index) const
{
	float left = 1 + index * (_CellWidth() + kCellSpacing);
	return BRect(left, 1, left + _CellWidth() - 1, _CellHeight());
}


void
IconChoiceView::_Choose(int32 index)
{
	if (!IsEnabled() || index < 0 || index >= (int32)fChoices.size()
		|| index == Value())
		return;
	SetValue(index);
	Invoke();
}
