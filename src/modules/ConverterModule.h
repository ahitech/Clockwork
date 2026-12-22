/*
 * Copyright 2026, Alexey Burshtein <ahitech@gmail.com>
 */
#ifndef _CONVERTER_MODULE_H_
#define _CONVERTER_MODULE_H_

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Deskbar.h>
#include <Handler.h>
#include <Menu.h>
#include <PopUpMenu.h>
#include <MenuField.h>
#include <Message.h>
#include <Messenger.h>
#include <String.h>
#include <StringView.h>
#include <View.h>
#include <PopUpMenu.h>
#include <Screen.h>
#include <String.h>
#include <TextControl.h>
#include <ctime>
#include <Dragger.h>
#include <Window.h>
#include "../core/HebrewDate.h"
#include "../core/JewishCalendar.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ConverterModule header"


const uint32	CONVERT_TO_GREGORIAN= 'cTGr';
const uint32	CONVERT_TO_HEBREW	= 'cTHb';
const uint32	TEXT_CHANGED		= 'cHgd';
const uint32	GREGORIAN_YEAR_CHG	= 'GYCH';
const uint32	HEBREW_YEAR_CHG		= 'HYCH';
const uint32	GREGORIAN_MONTH_CHG = 'GMCH';
const uint32	HEBREW_MONTH_CHG	= 'HMCH';
const uint32	GREGORIAN_DAY_CHG	= 'GDCH';
const uint32	HEBREW_DAY_CHG		= 'HDCH';

class NumbersTextControl : public BTextControl {
public:
	NumbersTextControl( uint allowedDigits,
						const char* name,
						const char* label,
						const char* data,
						BMessage* message = nullptr);
	NumbersTextControl (BMessage *in);
	virtual ~NumbersTextControl() {};
	virtual status_t Archive(BMessage* out, bool deep = true);
	virtual void AttachedToWindow();
	virtual void MessageReceived(BMessage* in);
	virtual status_t SetMessage(BMessage* message) {
		fToSendUponChange = message; return B_OK;
	}
	virtual void SetMaxValue(int value) { fMaxValue = value; }
	virtual void SetMinValue(int value = 0) { fMinValue = value; }
	void SetStringToReplace(const char* );
	void SetHandler (BHandler* in) {
		fTarget = in;
	}

private:
	char buffer[50];
	BString fOldValue;
	uint fAllowedDigits;
	bool fSanitizing;
	BMessage* fToSendUponChange;
	BHandler* fTarget;
	void SanitizeText();
	int fMaxValue;		/// 0 = no max value
	int fMinValue;		/// Default = 0
};



class ConverterModuleView : public BBox {
public:
	ConverterModuleView(BRect frame);
	ConverterModuleView(BMessage* in);
	~ConverterModuleView() {};
	
	void MessageReceived(BMessage* in) override;
	void AttachedToWindow() override;
	status_t Archive(BMessage* into, bool deep = true) const override;
	static BArchivable* Instantiate(BMessage* from);

private:
	BButton* fToGregorian;
	BButton* fToHebrew;
	BView*	 fContentView;
	BStringView* fGregorianStringView;
	BStringView* fHebrewStringView;
	GregorianDate	fGregorianDate;
	HebrewDate		fHebrewDate;
	
	NumbersTextControl*	fHYear;
	NumbersTextControl* fGYear;
	BMenuField*		fHMonth;
	BPopUpMenu*		fHMonths;
	BMenuField*		fGMonth;
	BPopUpMenu*		fGMonths;
	BMenuField*		fGDay;
	BPopUpMenu*		fGDays;
	BMenuField*		fHDay;
	BPopUpMenu*		fHDays;
	
	BString fGregorianDateString;
	BString fHebrewDateString;
	JewishCalendar fJewishCalendar;
	
	void SetToHebrewDate(HebrewDate in);
	void SetToGregorianDate(GregorianDate in);
	
	void Init();
	void InitializeDateFields();
	void AddDragger();
	void InitializeDatesToToday();
	void BuildHebrewMonthsMenu(uint hebrewYear);
	void BuildGregorianMonthsMenu();
	void BuildHebrewDaysMenus(uint hebrewYear, uint hebrewMonth);
	void BuildGregorianDaysMenus(uint gregorianYear, uint gregorianMonth);
	void ClearMenu(BMenu* );
	int FindCurrentlySelectedItem(BPopUpMenu*, const char* string);
	void SelectDay(BPopUpMenu* menu, int day);
};


#endif // _CONVERTER_MODULE_H_
