#include "NextHoliday.h"

#include <AppDefs.h>
#include <Application.h>
#include <Cursor.h>
#include <GroupLayout.h>
#include <GroupLayoutBuilder.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <Message.h>
#include <Font.h>
#include <Locale.h>
#include <View.h>
#include <StringView.h>
#include <ctime>
#include <stdio.h>
#include <cstdio>
#include <string>
#include <unordered_map>
#include "../../lib/hdate.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NextHolidayModule"

void ClickableStringView::MouseDown(BPoint where) {
	if (Window() != nullptr && target != nullptr) {
		BMessage* toSend = new BMessage(ToggleDateLanguage);
		Window()->PostMessage(toSend, target);
	}
}

void ClickableStringView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	switch (transit) {
		case B_ENTERED_VIEW:
			be_app->SetCursor(new BCursor(B_CURSOR_ID_HELP));
			break;

		case B_EXITED_VIEW:
			be_app->SetCursor(B_CURSOR_SYSTEM_DEFAULT);
			break;

		default:
			break;
	}

	BStringView::MouseMoved(where, transit, dragMessage);
}


NextHolidayModule::NextHolidayModule(BRect frame) :
	BBox(frame,
		 B_TRANSLATE("Next Holiday"),
		 B_FOLLOW_H_CENTER | B_FOLLOW_V_CENTER,
		 B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE | B_FRAME_EVENTS | B_PULSE_NEEDED )
{
	Init();
	AddDragger();
}

NextHolidayModule::NextHolidayModule(BMessage* in) :
	BBox(in)
{
	SetFlags(Flags() | B_PULSE_NEEDED);
	Init();
	AddDragger();

	// Restore Diaspora setting (default is checked).
	bool diaspora = true;
	if (in->FindBool("diaspora", &diaspora) == B_OK && fDiasporaCheckBox != nullptr) {
		fDiasporaCheckBox->SetValue(diaspora ? B_CONTROL_ON : B_CONTROL_OFF);
	}
	UpdateCurrentHoliday(fToday, fDirection);
}

NextHolidayModule::~NextHolidayModule() {
	
}

BArchivable* NextHolidayModule::Instantiate (BMessage* in) {
	if (validate_instantiation(in, "NextHolidayModule")) {
		return new NextHolidayModule(in);
	}
	return NULL;
}

status_t NextHolidayModule::Archive(BMessage* out, bool deep) const
{
	status_t toReturn = BBox::Archive(out, deep);
	if (toReturn != B_OK) { return toReturn; }
	out->AddString("add_on", "application/x-vnd.clockwork-app");
	out->AddString("class", "NextHolidayModule");
	if (fDiasporaCheckBox != nullptr) {
		out->AddBool("diaspora", fDiasporaCheckBox->Value() == B_CONTROL_ON);
	}
	return B_OK;
}

void NextHolidayModule::AddDragger() {
	BRect rect(this->Bounds());
	rect.left = rect.right - 7;
	rect.top = rect.bottom - 7;
	BDragger* dragger = new BDragger (rect, this,
			B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM,
			B_WILL_DRAW);
	this->AddChild(dragger);
}

void NextHolidayModule::Init()
{
	fShownGregorianDate = true;		// We start with Gregorian date
	SetViewColor(B_TRANSPARENT_COLOR);
	SetLowColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	SetLabel(B_TRANSLATE("Next Hebrew Holiday"));
	fDirection = Direction::NEXT;

	SetFlags(Flags() | B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE
		| B_PULSE_NEEDED);

	fToday = GregorianDate(std::time(nullptr));
	fSelectedOffset = 0;
	fSelectedHolidayId = 0;

	fPrevHolidayButton = new BButton("Prev Holiday", "<",
		new BMessage(PrevHolidayMessage));
	
	// We start with the "previous" button disabled
	fPrevHolidayButton->SetEnabled(false);

	fNextHolidayButton = new BButton("Next Holiday", ">",
		new BMessage(NextHolidayMessage));
	

	fFirstLine = new BStringView("First Line", "First Line");
	fFirstLine->SetAlignment(B_ALIGN_CENTER);
	fSecondLine = new BStringView("Second Line", "Second Line");
	fSecondLine->SetAlignment(B_ALIGN_CENTER);
	fThirdLine = new ClickableStringView("Third Line", "Type: x", this);
	fThirdLine->SetAlignment(B_ALIGN_CENTER);
	fFourthLine = new BStringView("Fourth Line", "In x days");
	fFourthLine->SetAlignment(B_ALIGN_CENTER);
	fUpdateOnMidnight = new BCheckBox("Recalculate at midnight",
			B_TRANSLATE("Recalculate at midnight"),
			NULL);
	fDiasporaCheckBox = new BCheckBox("Diaspora",
			B_TRANSLATE("Diaspora"),
			new BMessage(kDiasporaChanged));
	fDiasporaCheckBox->SetValue(B_CONTROL_ON);

	BRect content = Bounds();
	content.InsetBy(6, 6);
	content.top += 10; // Leave room for the BBox label.

	BView* contentView = new BView(content, "holiday content",
		B_FOLLOW_ALL, B_WILL_DRAW);
	
	contentView->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
    contentView->SetLowColor(ui_color(B_PANEL_BACKGROUND_COLOR));

	BGroupLayout* mainLayout = new BGroupLayout(B_HORIZONTAL, 8);
	mainLayout->SetInsets(8, 10, 10, 10);
	contentView->SetLayout(mainLayout);
	
	mainLayout->AddView(fPrevHolidayButton);
	
	BView* textView = new BView("holiday text", B_WILL_DRAW);
	
	BGroupLayout* textLayout = new BGroupLayout(B_VERTICAL, 4);
	textLayout->SetInsets(0, 0, 0, 0);
	textView->SetLayout(textLayout);
	
	textLayout->AddView(fFirstLine);
	textLayout->AddView(fSecondLine);
	textLayout->AddView(fThirdLine);
	textLayout->AddView(fFourthLine);
	textLayout->AddView(fUpdateOnMidnight);
	textLayout->AddView(fDiasporaCheckBox);
	
	mainLayout->AddView(textView, 1.0f);
	
	mainLayout->AddView(fNextHolidayButton);

	AddChild(contentView);
	
	UpdateCurrentHoliday(fToday, fDirection);
}

void NextHolidayModule::AttachedToWindow()
{
	BView* parent = Parent();
	if ( Parent() )
      SetViewColor(Parent()->ViewColor());
	BBox::AttachedToWindow();
	if (Window() != NULL) {
		Window()->SetPulseRate(60 * 1000000LL);	// Once a minute
	}
	fNextHolidayButton->SetTarget(this);
	fPrevHolidayButton->SetTarget(this);
	if (fDiasporaCheckBox != nullptr)
		fDiasporaCheckBox->SetTarget(this);
	UpdateThirdLine();
}

void NextHolidayModule::Pulse()
{
	GregorianDate today(std::time(nullptr));

	if (today.year != fToday.year
			|| today.month != fToday.month
			|| today.day != fToday.day) {
		fToday = today;
		fSelectedOffset = 0;
		if (fUpdateOnMidnight->Value()) {
			UpdateCurrentHoliday(fToday, Direction::NEXT);
		}
		Invalidate();
	}
}

void NextHolidayModule::UpdateCurrentHoliday(GregorianDate fFrom, Direction dir)
{
	int holidayId = FindNextHolidayId(fFrom, dir);

	if (holidayId == 0) {
//		fFirstLine->SetText(B_TRANSLATE("No holiday found"));
		return;
	}
}

int NextHolidayModule::FindNextHolidayId(const GregorianDate& from, Direction direction) const
{	
	struct tm tempTM = TMFromGregorianDate(from);
	time_t	timeSinceEpoch;
	int holiday = 0;
	char buffer[30];
	hdate_struct tempHDate;
	const int diaspora = (fDiasporaCheckBox != nullptr
		&& fDiasporaCheckBox->Value() == B_CONTROL_ON) ? 1 : 0;
	
	do
	{
		int dateChange = 0;
		if (direction == Direction::PREVIOUS) {
			dateChange = -1;
		} else if (direction == Direction::NEXT) {
			dateChange = 1;
		}
		tempTM.tm_mday += dateChange;

		timeSinceEpoch = mktime(&tempTM);
		hdate_set_gdate(&tempHDate,
						tempTM.tm_mday,
						tempTM.tm_mon + 1,
						tempTM.tm_year + 1900);
		holiday = hdate_get_holyday (&tempHDate, diaspora);
	} while (holiday == 0);
	
	HebrewDate Hdate(tempHDate.hd_year, tempHDate.hd_mon, tempHDate.hd_day);
	
	
	fNextHolidayDate = fJewishCalendar.ToGregorianDate(Hdate);
	fSelectedHolidayId = holiday;
		
	switch (holidayNames[holiday].first) {
		case RELIGIOUS_MAJOR:
			sprintf(buffer, B_TRANSLATE("Judaic Major"));
			break;
		case RELIGIOUS_MINOR:
			sprintf(buffer, B_TRANSLATE("Judaic minor"));
			break;
		case TZOM:
			sprintf(buffer, B_TRANSLATE("Religious Fast"));
			break;
		case HOL_HAMOED:
			sprintf(buffer, B_TRANSLATE("Chol HaMoed"));
			break;
		case MINOR:
			sprintf(buffer, B_TRANSLATE("Rememberance day"));
			break;
		case CIVIL:
			sprintf(buffer, B_TRANSLATE("Civil holiday"));
			break;
		default:
			sprintf(buffer, B_TRANSLATE("Not a holiday"));
			break;
	};
	fSecondLine->SetText(buffer);
			

	fFirstLine->SetText(holidayNames[holiday].second);
	
	
	// Always show the difference relative to today's date.
	int days = DaysBetween(fToday, fNextHolidayDate);
	if (days == 0) {
		fFourthLine->SetText(B_TRANSLATE("Tonight"));
	} else if (days == 1) {
		fFourthLine->SetText(B_TRANSLATE("Tomorrow"));
	} else if (days == -1) {
		sprintf(buffer, B_TRANSLATE("Yesterday"));
		fFourthLine->SetText(buffer);
	} else if (days > 1) {
		sprintf(buffer, B_TRANSLATE("In %d days"), days);
		fFourthLine->SetText(buffer);
	} else {
		sprintf(buffer, B_TRANSLATE("%d days ago"), -days);
		fFourthLine->SetText(buffer);
	}
	UpdateThirdLine();
	return holiday;
}		
		
bool NextHolidayModule::FindHolidayByIdNearDate(int holidayId,
	const GregorianDate& nearDate, GregorianDate& outDate) const
{
	if (holidayId == 0)
		return false;

	const int diaspora = (fDiasporaCheckBox != nullptr
		&& fDiasporaCheckBox->Value() == B_CONTROL_ON) ? 1 : 0;

	// 1) Prefer the same holiday ID on the exact same date (common case).
	{
		hdate_struct hs;
		hdate_set_gdate(&hs, nearDate.day, nearDate.month, nearDate.year);
		if (hdate_get_holyday(&hs, diaspora) == holidayId) {
			outDate = nearDate;
			return true;
		}
	}

	// 2) Same holiday ID near the selected date (handles small date shifts).
	const int kWindowDays = 60;
	for (int delta = 1; delta <= kWindowDays; delta++) {
		for (int sign = -1; sign <= 1; sign += 2) {
			int d = delta * sign;
			struct tm tmDate = TMFromGregorianDate(nearDate);
			tmDate.tm_mday += d;
			time_t t = mktime(&tmDate);
			struct tm normalized;
			localtime_r(&t, &normalized);

			hdate_struct hs;
			hdate_set_gdate(&hs,
				normalized.tm_mday,
				normalized.tm_mon + 1,
				normalized.tm_year + 1900);
			int found = hdate_get_holyday(&hs, diaspora);
			if (found == holidayId) {
				outDate = GregorianDateFromTm(normalized);
				return true;
			}
		}
	}

	// 3) Fallback for mode-specific holidays (e.g. Acharon shel Pesach / Shavuot
	// 2nd day / Sukkot 2nd day / Simchat Torah in Israel): pick the holiday in
	// the new mode on the same date if any, otherwise the nearest holiday by
	// date. This keeps the selection anchored to the same holiday period and
	// avoids jumping to an unrelated "closest upcoming" holiday.
	{
		hdate_struct hs;
		hdate_set_gdate(&hs, nearDate.day, nearDate.month, nearDate.year);
		if (hdate_get_holyday(&hs, diaspora) != 0) {
			outDate = nearDate;
			return true;
		}
	}

	for (int delta = 1; delta <= kWindowDays; delta++) {
		for (int sign = -1; sign <= 1; sign += 2) {
			int d = delta * sign;
			struct tm tmDate = TMFromGregorianDate(nearDate);
			tmDate.tm_mday += d;
			time_t t = mktime(&tmDate);
			struct tm normalized;
			localtime_r(&t, &normalized);

			hdate_struct hs;
			hdate_set_gdate(&hs,
				normalized.tm_mday,
				normalized.tm_mon + 1,
				normalized.tm_year + 1900);
			if (hdate_get_holyday(&hs, diaspora) != 0) {
				outDate = GregorianDateFromTm(normalized);
				return true;
			}
		}
	}

	return false;
}

void NextHolidayModule::UpdateThirdLine() const
{
	char buffer[100];
	if (fShownGregorianDate)	// Gregorian date is shown
	{
		BString toDisplay;
		switch (fNextHolidayDate.month) {
			case 1:
				toDisplay << B_TRANSLATE("January");
				break;
			case 2:
				toDisplay << B_TRANSLATE("February");
				break;
			case 3:
				toDisplay << B_TRANSLATE("March");
				break;
			case 4:
				toDisplay << B_TRANSLATE("April");
				break;
			case 5:
				toDisplay << B_TRANSLATE("May");
				break;
			case 6:
				toDisplay << B_TRANSLATE("June");
				break;
			case 7:
				toDisplay << B_TRANSLATE("July");
				break;
			case 8:
				toDisplay << B_TRANSLATE("August");
				break;
			case 9:
				toDisplay << B_TRANSLATE("September");
				break;
			case 10:
				toDisplay << B_TRANSLATE("October");
				break;
			case 11:
				toDisplay << B_TRANSLATE("November");
				break;
			case 12:
				toDisplay << B_TRANSLATE("December");
				break;
			default:
				toDisplay << B_TRANSLATE("No month");
				break;
		};
		
		
		sprintf(buffer, B_TRANSLATE("On %d of %s, %d"),
			fNextHolidayDate.day, toDisplay.String(),
			fNextHolidayDate.year),
			
		fThirdLine->SetText(buffer);
		fShownGregorianDate = true;
	} else {
		// Hebrew date is shown
		HebrewDate Hdate =
			fJewishCalendar.ToHebrewDate(fNextHolidayDate);
		sprintf(buffer, B_TRANSLATE("On %d of %s, %d"),
			Hdate.Day(), JewishMonths[Hdate.Month()].name.String(),
			Hdate.Year());
		fThirdLine->SetText(buffer);
		fShownGregorianDate = false;
	}
}

void NextHolidayModule::MessageReceived(BMessage* in) {
	switch (in->what) {
		case ToggleDateLanguage:
			fShownGregorianDate = (fShownGregorianDate) ? false : true;
			UpdateThirdLine();
			break;
		case NextHolidayMessage:
			fSelectedOffset++;
			UpdateCurrentHoliday(fNextHolidayDate, Direction::NEXT);
			fPrevHolidayButton->SetEnabled(true);
			break;
		case PrevHolidayMessage:
			fSelectedOffset--;
			if (fSelectedOffset == 0) {
				fPrevHolidayButton->SetEnabled(false);
			}
			UpdateCurrentHoliday(fNextHolidayDate, Direction::PREVIOUS);
			break;
		case kDiasporaChanged:
		{
			// Recalculate using the selected Diaspora/Israel mode, preserving
			// the currently selected holiday identity (not the offset/index,
			// since holiday lists differ between modes).
			const int selectedId = fSelectedHolidayId;
			const GregorianDate selectedDate = fNextHolidayDate;
			const int offset = fSelectedOffset;

			GregorianDate resolvedDate;
			if (selectedId != 0
					&& FindHolidayByIdNearDate(selectedId, selectedDate, resolvedDate)) {
				// Re-display the same (or equivalent) holiday at its date in the new mode.
				fNextHolidayDate = resolvedDate;
				fSelectedOffset = offset;
				fPrevHolidayButton->SetEnabled(fSelectedOffset != 0);

				// Update name/type from the resolved date in the current mode.
				hdate_struct hs;
				hdate_set_gdate(&hs,
					resolvedDate.day, resolvedDate.month, resolvedDate.year);
				const int diaspora = (fDiasporaCheckBox != nullptr
					&& fDiasporaCheckBox->Value() == B_CONTROL_ON) ? 1 : 0;
				int holiday = hdate_get_holyday(&hs, diaspora);
				if (holiday == 0)
					holiday = selectedId;
				fSelectedHolidayId = holiday;

				char buffer[100];
				switch (holidayNames[holiday].first) {
					case RELIGIOUS_MAJOR:
						sprintf(buffer, B_TRANSLATE("Judaic Major")); break;
					case RELIGIOUS_MINOR:
						sprintf(buffer, B_TRANSLATE("Judaic minor")); break;
					case TZOM:
						sprintf(buffer, B_TRANSLATE("Religious Fast")); break;
					case HOL_HAMOED:
						sprintf(buffer, B_TRANSLATE("Chol HaMoed")); break;
					case MINOR:
						sprintf(buffer, B_TRANSLATE("Rememberance day")); break;
					case CIVIL:
						sprintf(buffer, B_TRANSLATE("Civil holiday")); break;
					default:
						sprintf(buffer, B_TRANSLATE("Not a holiday")); break;
				}
				fSecondLine->SetText(buffer);
				fFirstLine->SetText(holidayNames[holiday].second);

				int days = DaysBetween(fToday, fNextHolidayDate);
				if (days == 0) {
					fFourthLine->SetText(B_TRANSLATE("Tonight"));
				} else if (days == 1) {
					fFourthLine->SetText(B_TRANSLATE("Tomorrow"));
				} else if (days == -1) {
					sprintf(buffer, B_TRANSLATE("Yesterday"));
					fFourthLine->SetText(buffer);
				} else if (days > 1) {
					sprintf(buffer, B_TRANSLATE("In %d days"), days);
					fFourthLine->SetText(buffer);
				} else {
					sprintf(buffer, B_TRANSLATE("%d days ago"), -days);
					fFourthLine->SetText(buffer);
				}
				UpdateThirdLine();
			} else {
				// Holiday not observed in this mode (e.g. 8th day Pesach in Israel
				// / Acharon shel Pesach). Keep the selected holiday and recalculate
				// the day difference relative to today for the same date.
				fNextHolidayDate = selectedDate;
				fSelectedHolidayId = selectedId;
				fSelectedOffset = offset;
				fPrevHolidayButton->SetEnabled(fSelectedOffset != 0);

				char buffer[100];
				if (holidayNames.count(selectedId)) {
					switch (holidayNames[selectedId].first) {
						case RELIGIOUS_MAJOR:
							sprintf(buffer, B_TRANSLATE("Judaic Major")); break;
						case RELIGIOUS_MINOR:
							sprintf(buffer, B_TRANSLATE("Judaic minor")); break;
						case TZOM:
							sprintf(buffer, B_TRANSLATE("Religious Fast")); break;
						case HOL_HAMOED:
							sprintf(buffer, B_TRANSLATE("Chol HaMoed")); break;
						case MINOR:
							sprintf(buffer, B_TRANSLATE("Rememberance day")); break;
						case CIVIL:
							sprintf(buffer, B_TRANSLATE("Civil holiday")); break;
						default:
							sprintf(buffer, B_TRANSLATE("Not a holiday")); break;
					}
					fSecondLine->SetText(buffer);
					fFirstLine->SetText(holidayNames[selectedId].second);
				}

				int days = DaysBetween(fToday, fNextHolidayDate);
				if (days == 0) {
					fFourthLine->SetText(B_TRANSLATE("Tonight"));
				} else if (days == 1) {
					fFourthLine->SetText(B_TRANSLATE("Tomorrow"));
				} else if (days == -1) {
					sprintf(buffer, B_TRANSLATE("Yesterday"));
					fFourthLine->SetText(buffer);
				} else if (days > 1) {
					sprintf(buffer, B_TRANSLATE("In %d days"), days);
					fFourthLine->SetText(buffer);
				} else {
					sprintf(buffer, B_TRANSLATE("%d days ago"), -days);
					fFourthLine->SetText(buffer);
				}
				UpdateThirdLine();
			}
			break;
		}
		default:
			BBox::MessageReceived(in);
	}
}
