/*
 * PowerPlay — a guided tour of what's new: radio the BeOS way.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "TourWindow.h"

#include <Application.h>
#include <Button.h>
#include <CheckBox.h>
#include <Clipboard.h>
#include <Directory.h>
#include <FindDirectory.h>
#include <GradientLinear.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <Roster.h>
#include <StringView.h>
#include <TextView.h>
#include <Window.h>

#include "Constants.h"
#include "Stations.h"


static const uint32 kMsgTourStart = 'TStr';
static const uint32 kMsgTourBack = 'TBck';
static const uint32 kMsgTourNext = 'TNxt';
static const uint32 kMsgTourShowMe = 'TShw';

static const char* kSampleName = "SomaFM Groove Salad";
static const char* kSampleUrl = "https://ice1.somafm.com/groovesalad-128-mp3";


namespace {

enum Action {
	kNoAction, kSampleStation, kSomaFM, kPlaySample, kShowHeard, kDeskbarTitle,
	kCopyScripting, kShowRecordings
};

struct Step {
	const char*	title;
	const char*	text;
	Action		action;
};

const Step kSteps[] = {
	{ "Stations are files",
		"A radio station is a small file, as a person is a People file: "
		"its URL, genre and bit rate are attributes, shown as columns in "
		"Tracker and edited there. Copy one, mail it, zip it: it's a file."
		"\n\nShow me makes a station to try, Groove Salad, and opens the "
		"stations folder.",
		kSampleStation },
	{ "SomaFM's channels",
		"SomaFM is listener-supported radio from San Francisco, without "
		"ads: dozens of channels from ambient to lounge to indie. Get SomaFM "
		"channels, in the Radio menu, makes a station file for each, with its genre "
		"and what it plays, and fetching again brings the list up to date."
		"\n\nShow me gets them now.",
		kSomaFM },
	{ "The Radio menu is a query",
		"The Radio menu asks the file system for every station file, "
		"wherever it is, each time it opens: recently played first, then by "
		"genre. Change a station's genre in Tracker and the menu follows."
		"\n\nShow me plays Groove Salad; then open the Radio menu.",
		kPlaySample },
	{ "Now playing, on the file",
		"While a station plays, its file's Artist and Now playing columns "
		"change with every song, so a Tracker window shows them live. Every "
		"song heard is also a file of its own, with artist, title, station "
		"and time: a query finds what you heard yesterday.\n\n"
		"Show me opens the songs heard.",
		kShowHeard },
	{ "Drag and drop",
		"Drag the title at the top of PowerPlay's window to the Desktop or "
		"a Tracker window: a station file appears there. Drag a link from "
		"WebPositive onto PowerPlay and it plays. Dropping a Web bookmark "
		"file plays it too.",
		kNoAction },
	{ "A ticker in the Deskbar",
		"PowerPlay's meter in the Deskbar can scroll the song's title "
		"beside its needles: Show song title in Deskbar, in the Settings "
		"menu. A Deskbar down the side has no room for it, so there the "
		"title shows when the pointer rests on the meter.\n\n"
		"Show me puts it there.",
		kDeskbarTitle },
	{ "Scripting",
		"Other programs and shell scripts can ask PowerPlay what's playing, "
		"or have it play a station:\n\n"
		"    hey PowerPlay get Title\n"
		"    hey PowerPlay set URL to http://…\n\n"
		"Show me copies these to the clipboard.",
		kCopyScripting },
	{ "Record the radio",
		"Record stream, in the Radio menu, saves what a station plays, a file per song "
		"named after it, with the artist and title as attributes, in "
		"Radio recordings in your home folder.\n\n"
		"Show me opens that folder.",
		kShowRecordings },
};
const int32 kStepCount = sizeof(kSteps) / sizeof(kSteps[0]);


// A button as 1970s as the radio it starts: sunset stripes, white
// letters with a brown shadow.
class GroovyButton : public BButton {
public:
	GroovyButton(const char* name, const char* label, BMessage* message)
		:
		BButton(name, label, message)
	{
		SetFont(be_bold_font);
	}

	virtual void Draw(BRect updateRect)
	{
		static const rgb_color kBands[] = {
			{250, 214, 80, 255}, {245, 165, 35, 255}, {232, 111, 22, 255},
			{168, 70, 22, 255}, {110, 52, 20, 255}
		};
		const int32 count = sizeof(kBands) / sizeof(kBands[0]);
		BRect bounds = Bounds();
		SetHighColor(ViewColor());
		FillRect(bounds);

		BRect face = bounds.InsetByCopy(1, 1);
		BGradientLinear stripes(face.LeftTop(), face.LeftBottom());
		for (int32 i = 0; i < count; i++) {
			// Two stops at each edge: bands, not a blend
			stripes.AddColor(kBands[i], 255.0f * i / count);
			stripes.AddColor(kBands[i], 255.0f * (i + 1) / count - 0.5f);
		}
		float radius = face.Height() / 2;
		FillRoundRect(face, radius, radius, stripes);
		if (Value() == B_CONTROL_ON) {
			// Pressed: darker
			SetDrawingMode(B_OP_ALPHA);
			SetHighColor(0, 0, 0, 60);
			FillRoundRect(face, radius, radius);
			SetDrawingMode(B_OP_COPY);
		}
		SetHighColor(IsFocus() && Window()->IsActive()
			? ui_color(B_KEYBOARD_NAVIGATION_COLOR) : kBands[count - 1]);
		StrokeRoundRect(face, radius, radius);

		font_height height;
		GetFontHeight(&height);
		float width = StringWidth(Label());
		float shift = Value() == B_CONTROL_ON ? 1 : 0;
		BPoint where(floorf(face.left + (face.Width() - width) / 2) + shift,
			floorf(face.top + (face.Height() + height.ascent
				- height.descent) / 2) + shift);
		SetDrawingMode(B_OP_OVER);
		SetHighColor(kBands[count - 1]);
		DrawString(Label(), where + BPoint(1, 1));
		SetHighColor(255, 255, 255);
		DrawString(Label(), where);
		SetDrawingMode(B_OP_COPY);
	}

	virtual BSize MinSize()
	{
		BSize size = BButton::MinSize();
		size.width += 24;
		size.height += 4;
		return size;
	}
};


void
show_folder(const BPath& folder)
{
	create_directory(folder.Path(), 0755);
	entry_ref ref;
	if (get_ref_for_path(folder.Path(), &ref) == B_OK)
		be_roster->Launch(&ref);
}


// The sample station's file, made if it isn't there: where getting
// SomaFM's channels puts it, so it's the same station
bool
sample_station(BPath& path)
{
	BPath folder;
	if (stations_folder(folder) != B_OK || folder.Append("SomaFM") != B_OK
		|| create_directory(folder.Path(), 0755) != B_OK)
		return false;
	path.SetTo(folder.Path(), kSampleName);
	return BEntry(path.Path()).Exists()
		|| save_station(folder, kSampleName, kSampleUrl, "Ambient",
			"128 kbit/s", &path) == B_OK;
}


class TourWindow : public BWindow {
public:
	TourWindow(bool dontShowAgain)
		:
		BWindow(BRect(0, 0, 400, 260), "What's new in PowerPlay",
			B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
				| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
		fStep(-1)
	{
		fTitle = new BStringView("title", "");
		BFont font(be_bold_font);
		font.SetSize(font.Size() * 1.4f);
		fTitle->SetFont(&font);

		fText = new BTextView("text");
		fText->MakeEditable(false);
		fText->MakeSelectable(false);
		fText->SetWordWrap(true);
		fText->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		fText->SetExplicitMinSize(BSize(be_plain_font->StringWidth("m") * 34,
			be_plain_font->Size() * 13));

		fDontShow = new BCheckBox("don't show", "Don't show this again",
			NULL);
		fDontShow->SetValue(dontShowAgain ? B_CONTROL_ON : B_CONTROL_OFF);
		fPage = new BStringView("page", "");

		fSkip = new BButton("skip", "Skip", new BMessage(B_QUIT_REQUESTED));
		fGroovy = new GroovyButton("start", "Groovy! Show me",
			new BMessage(kMsgTourStart));
		fBack = new BButton("back", "Back", new BMessage(kMsgTourBack));
		fShowMe = new BButton("show me", "Show me", new BMessage(kMsgTourShowMe));
		fNext = new BButton("next", "Next", new BMessage(kMsgTourNext));

		BLayoutBuilder::Group<>(this, B_VERTICAL)
			.SetInsets(B_USE_WINDOW_SPACING)
			.Add(fTitle)
			.Add(fText)
			.AddGroup(B_HORIZONTAL)
				.Add(fDontShow)
				.AddGlue()
				.Add(fPage)
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(fSkip)
				.Add(fBack)
				.AddGlue()
				.Add(fShowMe)
				.Add(fGroovy)
				.Add(fNext)
			.End();
		_ShowStep(-1);
		CenterOnScreen();
	}

	virtual bool QuitRequested()
	{
		BMessage done(kMsgTourDone);
		done.AddBool("don't show", fDontShow->Value() == B_CONTROL_ON);
		be_app->PostMessage(&done);
		return true;
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgTourStart:
				_ShowStep(0);
				break;
			case kMsgTourBack:
				_ShowStep(fStep - 1);
				break;
			case kMsgTourNext:
				if (fStep + 1 < kStepCount)
					_ShowStep(fStep + 1);
				else
					PostMessage(B_QUIT_REQUESTED);
				break;
			case kMsgTourShowMe:
				_ShowMe(kSteps[fStep].action);
				break;
			default:
				BWindow::MessageReceived(message);
		}
	}

private:
	static void _SetShown(BView* view, bool shown)
	{
		if (shown && view->IsHidden(view))
			view->Show();
		else if (!shown && !view->IsHidden(view))
			view->Hide();
	}

	// -1: the welcome page
	void _ShowStep(int32 step)
	{
		fStep = step;
		bool welcome = step < 0;
		if (welcome) {
			fTitle->SetText("Radio, the BeOS way");
			fText->SetText("PowerPlay now plays Internet radio, and keeps "
				"it where a BeOS keeps everything: in files with "
				"attributes. Stations are files, the Radio menu is a "
				"query, every song you hear is logged, and other programs "
				"can ask what's on.\n\nThe tour takes a minute, and can "
				"show you each part working.");
		} else {
			fTitle->SetText(kSteps[step].title);
			fText->SetText(kSteps[step].text);
			BString page;
			page.SetToFormat("%" B_PRId32 " of %" B_PRId32, step + 1,
				kStepCount);
			fPage->SetText(page);
			fNext->SetLabel(step + 1 < kStepCount ? "Next" : "Done");
			fBack->SetEnabled(step > 0);
		}
		_SetShown(fSkip, welcome);
		_SetShown(fGroovy, welcome);
		_SetShown(fPage, !welcome);
		_SetShown(fBack, !welcome);
		_SetShown(fNext, !welcome);
		_SetShown(fShowMe, !welcome && kSteps[step].action != kNoAction);
		SetDefaultButton(welcome ? (BButton*)fGroovy : fNext);
	}

	void _ShowMe(Action action)
	{
		BPath path;
		switch (action) {
			case kSampleStation:
				if (sample_station(path))
					be_app->PostMessage(kMsgShowStations);
				break;
			case kSomaFM:
#ifndef APP_VOS
				be_app->PostMessage(kMsgGetSomaFM);
#endif
				break;
			case kPlaySample:
				if (sample_station(path)) {
					BMessage play(kMsgPlayStation);
					play.AddString("path", path.Path());
					be_app->PostMessage(&play);
				}
				break;
			case kShowHeard:
				if (heard_folder(path) == B_OK)
					show_folder(path);
				break;
			case kDeskbarTitle:
				be_app->PostMessage(kMsgTourDeskbar);
				break;
			case kCopyScripting:
				if (be_clipboard->Lock()) {
					be_clipboard->Clear();
					const char* text = "hey PowerPlay get Title\n"
						"hey PowerPlay set URL to " "http://ice1.somafm.com/"
						"groovesalad-128-mp3\n";
					be_clipboard->Data()->AddData("text/plain", B_MIME_TYPE,
						text, strlen(text));
					be_clipboard->Commit();
					be_clipboard->Unlock();
				}
				break;
			case kShowRecordings:
				if (recordings_folder(path) == B_OK)
					show_folder(path);
				break;
			case kNoAction:
				break;
		}
	}

	int32			fStep;
	BStringView*	fTitle;
	BTextView*		fText;
	BCheckBox*		fDontShow;
	BStringView*	fPage;
	BButton*		fSkip;
	BButton*		fGroovy;
	BButton*		fBack;
	BButton*		fShowMe;
	BButton*		fNext;
};

}	// namespace


void
ShowTourWindow(bool dontShowAgain)
{
	(new TourWindow(dontShowAgain))->Show();
}
