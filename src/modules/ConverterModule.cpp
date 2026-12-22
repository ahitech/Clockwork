/*
 * Copyright 2026, Alexey Burshtein <ahitech@gmail.com>
 */


#include "ConverterModule.h"
#include <GridLayout.h>
#include <MenuItem.h>
#include <stdio.h>
#include <string.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ConverterModule"

//	-----==< NumbersTextControl >==-----

NumbersTextControl::NumbersTextControl( uint allowedDigits,
						const char* name,
						const char* label,
						const char* data,
						BMessage* message) :
		BTextControl(name, label, data, message),
		fAllowedDigits(allowedDigits),
		fSanitizing(false),
		fToSendUponChange(nullptr),
		fMaxValue(0),
		fMinValue(0)
		
{
	buffer[0] = '\0';
};

NumbersTextControl::NumbersTextControl(BMessage* in)
	:	BTextControl(in),
		fSanitizing(false),
		fToSendUponChange(nullptr),
		fMaxValue(0),
		fMinValue(0)
{
	if (in->FindInt32("Allowed Digits", (int32*)(&fAllowedDigits)) != B_OK)
		fAllowedDigits = 4;
	const char* replace = nullptr;
	if (in->FindString("String to replace", &replace) == B_OK && replace != nullptr)
		strncpy(buffer, replace, sizeof(buffer) - 1);
	else
		buffer[0] = '\0';
	buffer[sizeof(buffer) - 1] = '\0';
	if (in->FindInt32("Max Value", &fMaxValue) != B_OK)
		fMaxValue = 0;
	if (in->FindInt32("Min Value", &fMinValue) !=  B_OK)
		fMinValue = 0;
}


status_t NumbersTextControl::Archive(BMessage* out, bool deep)
{
	status_t toReturn = BTextControl::Archive(out, deep);
	if (toReturn != B_OK) {
		return toReturn;
	}
	toReturn = out->AddInt32("Allowed Digits", static_cast<int32>(fAllowedDigits));
	if (toReturn != B_OK) {
		return toReturn;
	}
	toReturn = out->AddString("String to replace", buffer);
	if (toReturn != B_OK) {
		return toReturn;
	}
	toReturn = out->AddInt32("Max Value", static_cast<int32>(fMaxValue));
	if (toReturn != B_OK) {
		return toReturn;
	}
	toReturn = out->AddInt32("Min Value", static_cast<int32>(fMinValue));
	if (toReturn != B_OK) {
		return toReturn;
	}
	return toReturn;
}

void NumbersTextControl::SetStringToReplace(const char* string)
{
	strncpy(buffer, string, 50);
}

void NumbersTextControl::MessageReceived(BMessage* in) {
	switch (in->what)
	{
		case (TEXT_CHANGED):
		{
			SanitizeText();
			break;
		}
		default:
			BTextControl::MessageReceived(in);
			break;
	}
}

void NumbersTextControl::AttachedToWindow()
{
	BView* parent = Parent();
	if ( Parent() )
      SetViewColor(Parent()->ViewColor());
    BTextControl::AttachedToWindow();
    SetModificationMessage(new BMessage(TEXT_CHANGED));
	SetTarget(this);
}

void NumbersTextControl::SanitizeText()
{
	if (fSanitizing) {
		return;		// Only one sanitization at a time
	}
	fSanitizing = true;

	BString source(Text());
	if (source == fOldValue) {
		fSanitizing = false;
		return;
	}
	BString clean;

	for (int32 i = 0; i < source.CountChars(); i++) {
		BString ch;
		source.CopyCharsInto(ch, i, 1);
		if (ch.Length() == 1 && ch[0] >= '0' && ch[0] <= '9') {
			clean << ch;
		}
	}

	while ((uint)clean.CountChars() > fAllowedDigits) {
				clean.Remove(0, 1);
	}
	
	SetText(clean.String());
	TextView()->Select(fAllowedDigits, fAllowedDigits);
	fOldValue = clean;
	if (fToSendUponChange != nullptr) {
		int newValue = 0;
		if (clean.Length() != 0) {
			newValue = std::stoi(clean.String());
		} else {
			newValue = 0;
		}
		fToSendUponChange->ReplaceInt32(buffer, newValue);
	}
	if (fTarget != nullptr) {
		fTarget->MessageReceived(fToSendUponChange);
	}
	fSanitizing = false;
}




//	-----==< ConverterModuleView >==-----

ConverterModuleView::ConverterModuleView(BRect frame) :
	BBox(frame,
		 B_TRANSLATE("Converter"),
		 B_FOLLOW_H_CENTER | B_FOLLOW_V_CENTER,
		 B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE | B_FRAME_EVENTS | B_PULSE_NEEDED )
{
	Init();
	AddDragger();
}

ConverterModuleView::ConverterModuleView(BMessage* in)
	: BBox(in)
{
	SetFlags(Flags() | B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE | B_PULSE_NEEDED);

	// Rebuild the UI from scratch for a clean replicant state.
	// (Archived children, if any, are removed to avoid duplicates.)
	BView* child;
	while ((child = ChildAt(0)) != nullptr) {
		RemoveChild(child);
		delete child;
	}

	Init();
	AddDragger();
	// Initial date upon loading from archive: current date.
	InitializeDatesToToday();
}

void ConverterModuleView::Init()
{
	SetFlags(Flags() | B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE
		| B_PULSE_NEEDED);
	SetLabel(B_TRANSLATE("Converter"));

	fGregorianDate = GregorianDate(std::time(nullptr));
	fHebrewDate = fJewishCalendar.ToHebrewDate(fGregorianDate);
	
	fGregorianStringView = new BStringView("Gregorian",
		B_TRANSLATE("Gregorian:"));
	fHebrewStringView = new BStringView("Hebrew",
		B_TRANSLATE("Hebrew:"));

	fToGregorian = new BButton("Convert to Gregorian", "↑",
		new BMessage(CONVERT_TO_GREGORIAN));
	fToHebrew = new BButton("Convert to Hebrew", "↓",
		new BMessage(CONVERT_TO_HEBREW));

	BRect content = Bounds();
	content.InsetBy(6, 6);
	content.top += 10; // Leave room for the BBox label.

	fContentView = new BView(content, "converter content",
		B_FOLLOW_ALL, B_WILL_DRAW | B_SUPPORTS_LAYOUT);
	
	BGridLayout* mainLayout = new BGridLayout();
	mainLayout->SetInsets(8, 10, 10, 10);
	fContentView->SetLayout(mainLayout);
	
	fGDays = new BPopUpMenu("Gregorian days");
	fHDays = new BPopUpMenu("Hebrew days");
	fGMonths = new BPopUpMenu("Gregorian months");
	fHMonths = new BPopUpMenu("Hebrew months");
	
	BMessage* toSend;
	char buffer[50];
	
	sprintf(buffer, "%4d", fHebrewDate.Year());
	fHYear = new NumbersTextControl(4, "Hebrew year", B_TRANSLATE("Year"), buffer);
	fHYear->SetMaxValue(6000);
	fHYear->SetMinValue(5000);
	

	sprintf(buffer, "%4d", fGregorianDate.year);
	fGYear = new NumbersTextControl(4, "Gregorian year", B_TRANSLATE("Year"), buffer);
	fGYear->SetMaxValue(3000);
	fGYear->SetMinValue(1700);


	fHMonth = new BMenuField("Hebrew month", B_TRANSLATE("Month"), fHMonths);
	fGMonth = new BMenuField("Gregorian month", B_TRANSLATE("Month"), fGMonths);
	
	fHDay = new BMenuField("Hebrew day", B_TRANSLATE("Day"), fHDays);
	fGDay = new BMenuField("Gregorian day", B_TRANSLATE("Day"), fGDays);
	
	mainLayout->AddView(fToGregorian, 0, 0, 1, 2);
	mainLayout->AddView(fGregorianStringView, 1, 0);
	mainLayout->AddView(fGYear, 2, 0);
	mainLayout->AddView(fHYear, 2, 1);
	mainLayout->AddView(fGMonth, 3, 0);
	mainLayout->AddView(fHMonth, 3, 1);
	mainLayout->AddView(fGDay, 4, 0);
	mainLayout->AddView(fHDay, 4, 1);
	mainLayout->AddView(fHebrewStringView, 1, 1);
	mainLayout->AddView(fToHebrew, 5, 0, 1, 2);
	
	fContentView->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
    fContentView->SetLowColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	
	fContentView->InvalidateLayout();
	
	this->AddChild(fContentView);
}

void ConverterModuleView::AddDragger() {
	BRect rect(this->Bounds());
	rect.left = rect.right - 7;
	rect.top = rect.bottom - 7;
	BDragger* dragger = new BDragger (rect, this,
			B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM,
			B_WILL_DRAW);
	this->AddChild(dragger);
}

status_t ConverterModuleView::Archive(BMessage* into, bool deep) const
{
	status_t toReturn = BBox::Archive(into, deep);
	if (toReturn != B_OK) {
		fprintf(stderr, "BBox::Archive -> %s\n", strerror(toReturn));
		return toReturn;
	}
	into->AddString("add_on", "application/x-vnd.clockwork-app");
	into->AddString("class", "ConverterModuleView");
	return B_OK;
}

BArchivable* ConverterModuleView::Instantiate(BMessage* in)
{
	if (validate_instantiation(in, "ConverterModuleView")) {
		return new ConverterModuleView(in);
	}
	return NULL;
}

void ConverterModuleView::AttachedToWindow()
{
	BMessage* toSend;
	BView* parent = Parent();
	if ( Parent() )
      SetViewColor(Parent()->ViewColor());
	BBox::AttachedToWindow();
	if (Window() != NULL) {
		Window()->SetPulseRate(60 * 1000000LL);	// Once a minute
	}
		
	InitializeDatesToToday();
	InitializeDateFields();

	fToGregorian->SetTarget(this);
	fToHebrew->SetTarget(this);
	
	if (fHMonths) fHMonths->SetTargetForItems(this);
	if (fGMonths) fGMonths->SetTargetForItems(this);
	if (fHDays) fHDays->SetTargetForItems(this);
	if (fGDays) fGDays->SetTargetForItems(this);
	
	toSend = new BMessage(HEBREW_YEAR_CHG);
	toSend->AddInt32("Year", fHebrewDate.Year());
	fHYear->SetStringToReplace("Year");
	fHYear->SetMessage(toSend);
	fHYear->SetHandler(this);

	toSend = new BMessage(GREGORIAN_YEAR_CHG);
	toSend->AddInt32("Year", fGregorianDate.year);
	fGYear->SetStringToReplace("Year");
	fGYear->SetMessage(toSend);
	fGYear->SetHandler(this);
}

void ConverterModuleView::MessageReceived(BMessage* in) {
	switch (in->what) {
		case CONVERT_TO_GREGORIAN:
			printf("Going to convert date %4d-%d-%d to Gregorian!\n",
				fHebrewDate.Year(), fHebrewDate.Month(), fHebrewDate.Day());
			SetToHebrewDate(fHebrewDate);
			break;
		case CONVERT_TO_HEBREW:
			printf("Going to convert date %4d-%d-%d to Hebrew!\n",
				fGregorianDate.year, fGregorianDate.month, fGregorianDate.day);
			SetToGregorianDate(fGregorianDate);
			break;
		case GREGORIAN_DAY_CHG:
		{
			int32 newDay = 0;
			if (in->FindInt32("Day", &newDay) != B_OK)
				break;
			fGregorianDate.day = newDay;
			break;
		}
		case HEBREW_DAY_CHG:
		{
			int32 newDay = 0;
			if (in->FindInt32("Day", &newDay) != B_OK)
				break;
			fHebrewDate.SetDay(newDay);
			break;
		}
		case GREGORIAN_YEAR_CHG:
		{
			int32 newYear = 0;
			if (in->FindInt32("Year", &newYear) != B_OK)
				break;
			fGregorianDate.year = newYear;
			BuildGregorianMonthsMenu();
			BuildGregorianDaysMenus(newYear, fGregorianDate.month);
			break;
		}
		case HEBREW_YEAR_CHG:
		{
			int32 newYear = 0;
			if (in->FindInt32("Year", &newYear) != B_OK)
				break;
			fHebrewDate.SetYear(newYear);
			BuildHebrewMonthsMenu(newYear);
			BuildHebrewDaysMenus(fHebrewDate.Year(), fHebrewDate.Month());
			break;
		}
		case GREGORIAN_MONTH_CHG:
		{
			int32 newMonth = 0;
			if (B_OK != in->FindInt32("Month", &newMonth) ||
				newMonth < 1 ||
				newMonth > 12)
			{
				return;
			}

			fGregorianDate.month = (uint)newMonth;
			BuildGregorianDaysMenus(fGregorianDate.year,
				fGregorianDate.month);
			break;
		}
		case HEBREW_MONTH_CHG:
		{
			int32 newMonth = 0;
			if (B_OK != in->FindInt32("Month", &newMonth) ||
				newMonth < 1 ||
				newMonth > 14)
			{
				return;
			}
			fHebrewDate.SetMonth(newMonth);
			BuildHebrewDaysMenus(fHebrewDate.Year(), fHebrewDate.Month());
			break;
		}
		default:
			BBox::MessageReceived(in);
	}
}

void ConverterModuleView::InitializeDatesToToday()
{
	fGregorianDate = GregorianDate(std::time(nullptr));
	SetToGregorianDate(fGregorianDate);
	this->Invalidate();
}

void ConverterModuleView::SetToHebrewDate(HebrewDate in)
{
	char buffer[30];
	this->fGregorianDate = this->fJewishCalendar.ToGregorianDate(in);
	sprintf(buffer, "%4d", fGregorianDate.year);
	fGYear->SetText(buffer);
	BuildGregorianMonthsMenu();
	BMenuItem* item = fGMonths ? fGMonths->FindItem(GregorianMonthNames[fGregorianDate.month].String()) : nullptr;
	if (item != nullptr)
		item->SetMarked(true);
	BuildGregorianDaysMenus((uint)fGregorianDate.year, (uint)fGregorianDate.month);
	SelectDay(fGDays, fGregorianDate.day);
}

void ConverterModuleView::SetToGregorianDate(GregorianDate in)
{
	char buffer[50];
	this->fHebrewDate = this->fJewishCalendar.ToHebrewDate(in);
	sprintf(buffer, "%4d", fHebrewDate.Year());
	fHYear->SetText(buffer);
	BuildHebrewMonthsMenu(static_cast<uint>(fHebrewDate.Year()));
	BMenuItem* menuItem = nullptr;
	int counter = 0, limit = 14;
	while (counter <= limit) {
		menuItem = fHMonths->ItemAt(counter);
		if (menuItem == nullptr) {
//			fprintf(stderr, "Menuitem for month %d is null.\n", counter+1);
		} else {
//			fprintf(stderr, "Working on month %d (%s).\n",
//					counter+1,
//					JewishMonths[counter+1].name.String());
//			fflush(stderr);
			BMessage* message = menuItem->Message();
			int month = 0;
			if (message != nullptr) {
				message->FindInt32("Month", &month);
//				fprintf(stderr, "Working on month %d (%s). Month from BMessage is %d.\n",
//					counter,
//					JewishMonths[counter].name.String(),
//					month);
//				fflush(stderr);
				if (fHebrewDate.Month() == month) {
					menuItem->SetMarked(true);
					break;
				}
			}
		}
		counter++;
	}
	BuildHebrewDaysMenus(static_cast<uint>(fHebrewDate.Year()),
						 static_cast<uint>(fHebrewDate.Month()));	
	// Set correct day
	SelectDay(fHDays, fHebrewDate.Day());
	
}

void ConverterModuleView::InitializeDateFields()
{

}

void ConverterModuleView::BuildHebrewMonthsMenu(uint hebrewYear)
{
	BMenuItem* monthItem;
	ClearMenu(fHMonths);

	// Hebrew months menu
	for (int i = 1; i <= 14; i++) {
		if (fJewishCalendar.IsValidHebrewMonth(hebrewYear, i)) {
			BMessage* toSend = new BMessage(HEBREW_MONTH_CHG);
			toSend->AddInt32("Month", i);
			monthItem = new BMenuItem(JewishMonths[i].name.String(), toSend);
			fHMonths->AddItem(monthItem);
			if (fHebrewDate.Month() == i) {
				monthItem->SetMarked(true);
			}
		}
	}
	if (fHMonths->FindMarked() == nullptr && fHMonths->CountItems() > 0) {
		BMenuItem* first = fHMonths->ItemAt(0);
		if (first) {
			first->SetMarked(true);
			int32 month = 0;
			if (first->Message() && first->Message()->FindInt32("Month", &month) == B_OK)
				fHebrewDate.SetMonth(month);
		}
	}
	if (Window() != nullptr && fHMonths != nullptr) {
		fHMonths->SetTargetForItems(this);
	}
}

/**
 *	\brief		Finds the number corresponding to selected item in a menu
 *	\param[in]	menu	The menu to search for the item
 *	\param[in]	string	The string according to which searching
 *	\returns	The number associated with the selected item
 *				-1 in case of any error
 */
int ConverterModuleView::FindCurrentlySelectedItem(BPopUpMenu* menu,
			const char* stringToSearchFor)
{
	int toReturn = -1;	// No item selected
	if (menu == nullptr || stringToSearchFor == nullptr) {
		return toReturn;	// Error
	}
	BMenuItem* menuItem = menu->FindMarked();
	if (nullptr == menuItem) { return toReturn; }	// Error
	BMessage* message = menuItem->Message();
	if (B_OK != message->FindInt32(stringToSearchFor, (&toReturn))) {
		return -1;
	}
	return toReturn;	
}

void ConverterModuleView::BuildGregorianMonthsMenu() {
	BMenuItem* monthItem;
	BMessage* message;

	ClearMenu(fGMonths);
	
	// Gregorian menu
	for (int i=1; i<=12; i++) {
		message = new BMessage(GREGORIAN_MONTH_CHG);
		message->AddInt32("Month", i);
		monthItem = new BMenuItem(GregorianMonthNames[i].String(), message);
		fGMonths->AddItem(monthItem);
		if ((int)fGregorianDate.month == i) {
			monthItem->SetMarked(true);
		}
	}
	if (Window() != nullptr && fGMonths != nullptr) {
		fGMonths->SetTargetForItems(this);
	}
}

void ConverterModuleView::BuildHebrewDaysMenus(uint hebrewYear, uint hebrewMonth)
{	
	BMenuItem* dayItem;
	int selectedItem = FindCurrentlySelectedItem(fHDays, "Day");
	if (selectedItem == -1) { selectedItem = fHebrewDate.Day(); }
	if (selectedItem <= 0) { selectedItem = 1; }
	ClearMenu(fHDays);
	int limit = fJewishCalendar.DaysInHebrewMonth(hebrewYear, hebrewMonth);
	char buffer[10];
	for (int i = 1; i <= limit; i++) {
		BMessage* toSend = new BMessage(HEBREW_DAY_CHG);
		toSend->AddInt32("Day", i);
		sprintf (buffer, "%2d", i);
		dayItem = new BMenuItem(buffer, toSend);
		fHDays->AddItem(dayItem);
		if (i == selectedItem) {
			dayItem->SetMarked(true);
		}
	}
	if (fHDays->FindMarked() == nullptr) {
		dayItem = fHDays->ItemAt(limit > 0 ? limit - 1 : 0);
		if (dayItem != nullptr) {
			dayItem->SetMarked(true);
		}
	}
	if (BMenuItem* marked = fHDays->FindMarked()) {
		int32 day = 0;
		if (marked->Message() && marked->Message()->FindInt32("Day", &day) == B_OK)
			fHebrewDate.SetDay(day);
	}
	if (Window() != nullptr && fHDays != nullptr) {
		fHDays->SetTargetForItems(this);
	}
}

void ConverterModuleView::SelectDay(BPopUpMenu* menu, int dayIn)
{
	if (menu == nullptr) return;
	int limit = menu->CountItems();
	BMenuItem* item;
	BMessage* message;
	int counter = 0;
	int day = 0;
	
	while (counter < limit) {
		item = menu->ItemAt(counter);
		if (item == nullptr) { return; }
		message = item->Message();
		if (message == nullptr) { return; }
		if (B_OK != message->FindInt32("Day", &day)) { return; }
		if (day == dayIn) {
			item->SetMarked(true);
			return;
		} else {
			counter++;
		}
	}
	// If no corresponding day was found, do nothing.
}

void ConverterModuleView::BuildGregorianDaysMenus(uint year, uint month)
{
	BMenuItem* dayItem;
	int selectedItem = FindCurrentlySelectedItem(fGDays, "Day");
	if (selectedItem == -1) { selectedItem = (int)fGregorianDate.day; }
	if (selectedItem <= 0) { selectedItem = 1; }
	ClearMenu(fGDays);
	int limit = fJewishCalendar.DaysInGregorianMonth(year, month);
	char buffer[10];
	for (int i = 1; i <= limit; i++) {
		BMessage* toSend = new BMessage(GREGORIAN_DAY_CHG);
		toSend->AddInt32("Day", i);
		sprintf (buffer, "%2d", i);
		dayItem = new BMenuItem(buffer, toSend);
		fGDays->AddItem(dayItem);
		if (selectedItem == i) {
			dayItem->SetMarked(true);
		}
	}
	if (fGDays->FindMarked() == nullptr) {
		dayItem = fGDays->ItemAt(limit > 0 ? limit - 1 : 0);
		if (dayItem != nullptr) {
			dayItem->SetMarked(true);
		}
	}
	if (BMenuItem* marked = fGDays->FindMarked()) {
		int32 day = 0;
		if (marked->Message() && marked->Message()->FindInt32("Day", &day) == B_OK)
			fGregorianDate.day = (uint)day;
	}
	if (Window() != nullptr && fGDays != nullptr) {
		fGDays->SetTargetForItems(this);
	}
}

void ConverterModuleView::ClearMenu(BMenu* in)
{
	if (in == nullptr) return;
	while (BMenuItem* item = in->RemoveItem((int32)0)) {
		delete item;
	}
}
