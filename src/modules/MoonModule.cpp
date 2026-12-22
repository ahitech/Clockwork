
#include <Application.h>
#include <Catalog.h>
#include <Entry.h>
#include <Path.h>
#include <Rect.h>
#include <Roster.h>
#include <TranslationUtils.h>

#include <math.h>
#include <stdio.h>

#include "MoonModule.h"
#include "../core/HebrewDate.h"
#include "../core/JewishCalendar.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Moon Module"

MoonModule::MoonModule(BRect frame) :
	BBox(frame,
		 "Moon View",
		 B_FOLLOW_H_CENTER | B_FOLLOW_V_CENTER,
		 B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE | B_FRAME_EVENTS | B_PULSE_NEEDED ),
	fMoonPicture(nullptr),
	day(0),
	monthDays(0)
{
	Init();
	AddDragger();
}

MoonModule::MoonModule (BMessage* in) :
	BBox(in),
	fMoonPicture(NULL),
	day(0),
	monthDays(0)
{
	SetFlags(Flags() | B_PULSE_NEEDED);
	Init();
}

void MoonModule::Init() {
	SetViewColor(B_TRANSPARENT_COLOR);
	SetLowColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	fMoonPicture = LoadMoonPicture();
	this->SetLabel(B_TRANSLATE("Current moon phase"));	
	day = GetHebrewDate();
	monthDays = GetTotalDaysInCurrentHebrewMonth();
}

MoonModule::~MoonModule() {
	delete fMoonPicture;
	fMoonPicture = nullptr;
}

BArchivable* MoonModule::Instantiate (BMessage* in) {
	if (validate_instantiation(in, "MoonModule")) {
		return new MoonModule(in);
	}
	return NULL;
}

status_t MoonModule::Archive(BMessage* out, bool deep) const
{
	status_t toReturn = BBox::Archive(out, deep);
	if (toReturn != B_OK) { return toReturn; }
	out->AddString("add_on", "application/x-vnd.clockwork-app");
	out->AddString("class", "MoonModule");
	return B_OK;
}

void MoonModule::AddDragger() {
	BRect rect(this->Bounds());
	rect.left = rect.right - 7;
	rect.top = rect.bottom - 7;
	BDragger* dragger = new BDragger (rect, this,
			B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM,
			B_WILL_DRAW);
	this->AddChild(dragger);
}

BBitmap* MoonModule::LoadMoonPicture()
{
	const char* candidates[] = {
		"Moon.png",
		"./Moon.png",
		nullptr
	};

	BPath appPath;
	app_info info;
	BString appDirCandidate;
	if (be_app != nullptr
			&& be_app->GetAppInfo(&info) == B_OK) {
		BEntry appEntry(&info.ref);
		if (appEntry.GetPath(&appPath) == B_OK) {
			BPath dir;
			if (appPath.GetParent(&dir) == B_OK) {
				BPath imagePath(dir);
				if (imagePath.Append("Moon.png") == B_OK) {
					appDirCandidate = imagePath.Path();
				}
			}
		}
	}

	// Try common locations: current working dir and the app's directory.
	if (appDirCandidate.Length() > 0) {
		BEntry entry(appDirCandidate.String());
		if (entry.Exists()) {
			BBitmap* bitmap = BTranslationUtils::GetBitmap(appDirCandidate.String());
			if (bitmap != nullptr)
				return bitmap;
		}
	}

	for (int i = 0; candidates[i] != nullptr; i++) {
		BEntry entry(candidates[i]);
		if (!entry.Exists())
			continue;
		BBitmap* bitmap = BTranslationUtils::GetBitmap(candidates[i]);
		if (bitmap != nullptr)
			return bitmap;
	}

	return nullptr;
}


void MoonModule::Draw(BRect updateRect) {
	BBox::Draw(updateRect);
	DrawMoonPicture();
}

void MoonModule::DrawMoonPicture()
{
	if (fMoonPicture == nullptr)
		return;
	BRect bounds = this->Bounds(); 
	bounds.InsetBy(10, 20);
	float minSide = (bounds.Width() > bounds.Height()) ?
					bounds.Height() : bounds.Width();
	float xOffset = 20 + (bounds.Width() - minSide) / 2.0f;
	float yOffset = 20 + (bounds.Height() - minSide) / 2.0f;
	BRect targetSquare(	xOffset, yOffset,
						xOffset + minSide, yOffset + minSide);
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	DrawBitmap(fMoonPicture, fMoonPicture->Bounds(), targetSquare);
	SetDrawingMode(B_OP_COPY);
	
	DrawShadow(targetSquare);
}

void MoonModule::AttachedToWindow()
{
	BView* parent = Parent();
	if ( Parent() )
      SetViewColor(Parent()->ViewColor());
	BBox::AttachedToWindow();
	if (Window() != NULL) {
		Window()->SetPulseRate(60 * 1000000LL);	// Once a minute
	}
}

unsigned int	MoonModule::GetHebrewDate()
{
	HebrewDate hDate(std::time(nullptr), true);
	return static_cast<unsigned int>(hDate.Day());
}

unsigned int	MoonModule::GetTotalDaysInCurrentHebrewMonth()
{
	HebrewDate hDate(std::time(nullptr), true);
	JewishCalendar cal;
	int days = cal.DaysInHebrewMonth((uint)hDate.Year(), (uint)hDate.Month());
	return (days > 0) ? (unsigned int)days : 29;
}

BShape*
MoonModule::CreateShadowShape(BRect bounds)
{
	unsigned int currentDay = GetHebrewDate();
	unsigned int totalDays = GetTotalDaysInCurrentHebrewMonth();

	if (currentDay == 0 ||
		currentDay == 15 || 	// Full moon, no shade needed
		totalDays == 0	||
		currentDay > totalDays) 
	{
		return NULL;
	}

	float minSize = (bounds.Width() < bounds.Height())
		? bounds.Width() : bounds.Height();

	float radius = minSize / 2.0f;

	float centerX = bounds.left + bounds.Width() / 2.0f;
	float centerY = bounds.top + bounds.Height() / 2.0f;

	BPoint northPole(centerX, centerY - radius);
	BPoint southPole(centerX, centerY + radius);

	bool isWaxing = currentDay < 15;

	float k;
	if (isWaxing) {
		// k = 1.0f - (2.0f * (currentDay - 0.5) / 14.0f);
		k = 1.0f - (2.0f * (currentDay) / 15.0f);
	} else {
		unsigned int daysAfterFull = currentDay - 15;
		unsigned int secondHalfLength = totalDays - 15;
		k = 1.0f - (2.0f * daysAfterFull / (float)secondHalfLength);
	}

	const float kHalfCircleBezier = 4.0f / 3.0f;

	float terminatorControlX = centerX + k * radius * kHalfCircleBezier;

	BShape* shadowShape = new BShape();

	shadowShape->MoveTo(northPole);

	BPoint terminatorPoints[3] = {
		BPoint(terminatorControlX, northPole.y),
		BPoint(terminatorControlX, southPole.y),
		southPole
	};
	shadowShape->BezierTo(terminatorPoints);

	float edgeControlX = isWaxing
		? centerX - radius * kHalfCircleBezier
		: centerX + radius * kHalfCircleBezier;

	BPoint edgePoints[3] = {
		BPoint(edgeControlX, southPole.y),
		BPoint(edgeControlX, northPole.y),
		northPole
	};
	shadowShape->BezierTo(edgePoints);

	shadowShape->Close();

	return shadowShape;
}

void MoonModule::DrawShadow(BRect bounds) {
	BShape* shadowShape = CreateShadowShape(bounds);
	if (shadowShape == NULL) { return; }
	
	drawing_mode oldMode = this->DrawingMode();
	rgb_color	oldColor = this->HighColor();
	
	this->SetDrawingMode(B_OP_ALPHA);
	this->SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	
	this->SetHighColor(0, 0, 0, 160);
	this->FillShape(shadowShape);
	
	delete shadowShape;
	this->SetDrawingMode(oldMode);
	this->SetHighColor(oldColor);
}

void MoonModule::Pulse() {
	uint newDay = GetHebrewDate();
	uint newDaysInMonth = GetTotalDaysInCurrentHebrewMonth();
	if (newDay != day ||
		newDaysInMonth != monthDays) {
		day = newDay;
		monthDays = newDaysInMonth;
		Invalidate();
	}
}
