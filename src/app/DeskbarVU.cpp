/*
 * PowerPlay — the VU meter as a Deskbar replicant.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "DeskbarVU.h"

#include <Deskbar.h>
#include <Region.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <PopUpMenu.h>
#include <Roster.h>

#include "Constants.h"

#include <math.h>

static const uint32 kMsgCheckSubscription = 'Chck';
static const uint32 kMsgRemoveReplicant = 'Rmve';
static const bigtime_t kCheckInterval = 1000000;


// Room for the title beside the needles: the Deskbar takes items up to
// 129 pixels wide (and hangs, looking for room, on a wider one)
static const float kTitleWidth = 80;
static const float kScrollGap = 24;


DeskbarVU::DeskbarVU(bool withTitle)
	:
	VUView(kDeskbarItemName),
	fRunner(NULL),
	fLastLevels(0),
	fPlaying(false),
	fScroll(0)
{
	if (withTitle)
		ResizeBy(kTitleWidth, 0);
}


DeskbarVU::DeskbarVU(BMessage* archive)
	:
	VUView(archive),
	fRunner(NULL),
	fLastLevels(0),
	fPlaying(false),
	fScroll(0)
{
}


DeskbarVU::~DeskbarVU()
{
	delete fRunner;
}


/*static*/ DeskbarVU*
DeskbarVU::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, "DeskbarVU"))
		return NULL;
	return new DeskbarVU(archive);
}


status_t
DeskbarVU::Archive(BMessage* archive, bool deep) const
{
	status_t status = VUView::Archive(archive, deep);
#ifndef APP_VOS
	// On VitruvianOS the meter is an add-on of its own (below), which
	// Deskbar has loaded already: the app can't be loaded as one.
	if (status == B_OK)
		status = archive->AddString("add_on", kAppSignature);
#endif
	if (status == B_OK)
		status = archive->AddString("class", "DeskbarVU");
	return status;
}


void
DeskbarVU::AttachedToWindow()
{
	VUView::AttachedToWindow();
	BMessage check(kMsgCheckSubscription);
	fRunner = new BMessageRunner(BMessenger(this), &check, kCheckInterval);
	_Subscribe();
}


void
DeskbarVU::DetachedFromWindow()
{
	delete fRunner;
	fRunner = NULL;
	VUView::DetachedFromWindow();
}


void
DeskbarVU::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgMeterLevels:
		{
			float left = 0, right = 0;
			message->FindFloat("left", &left);
			message->FindFloat("right", &right);
			fPlaying = message->GetBool("playing", false);
			fLastLevels = system_time();
			SetLevels(left, right);
			BString title = message->GetString("title", "");
			if (title != fTitle) {
				fTitle = title;
				fScroll = 0;
				SetToolTip(fTitle.IsEmpty() ? NULL : fTitle.String());
				Invalidate();
			} else if (Bounds().Width() > MinSize().width && fPlaying
				&& StringWidth(fTitle.String())
					> Bounds().Width() - MinSize().width - 4) {
				// About 15 pixels a second at the levels' 30 a second
				fScroll += 0.5;
				Invalidate();
			}
			break;
		}

		case kMsgCheckSubscription:
			if (system_time() - fLastLevels > kCheckInterval) {
				// PowerPlay quit or isn't running yet: rest the needles
				// and look for it again.
				fPlaying = false;
				SetLevels(0, 0);
				_Subscribe();
			}
			break;

		case kMsgPlayPause:
		case kMsgStop:
		case kMsgPrevious:
		case kMsgNext:
			BMessenger(kAppSignature).SendMessage(message);
			break;

		case kMsgShowWindow:
			if (be_roster->IsRunning(kAppSignature))
				BMessenger(kAppSignature).SendMessage(message);
			else
				be_roster->Launch(kAppSignature);
			break;

		case kMsgRemoveReplicant:
			BDeskbar().RemoveItem(kDeskbarItemName);
			break;

		default:
			VUView::MessageReceived(message);
	}
}


void
DeskbarVU::MouseDown(BPoint where)
{
	_ShowMenu(ConvertToScreen(where));
}


void
DeskbarVU::Draw(BRect updateRect)
{
	VUView::Draw(updateRect);
	BRect text = Bounds();
	text.left = MinSize().width + 1;
	if (!text.IsValid())
		return;
	SetHighColor(ui_color(B_MENU_BACKGROUND_COLOR));
	FillRect(text);
	if (fTitle.IsEmpty())
		return;

	BFont font(be_plain_font);
	font.SetSize(10);
	SetFont(&font);
	font_height height;
	font.GetHeight(&height);
	float y = floorf((text.top + text.bottom + height.ascent
		- height.descent) / 2) + 1;
	float width = font.StringWidth(fTitle.String());
	SetHighColor(ui_color(B_MENU_ITEM_TEXT_COLOR));
	SetLowColor(ui_color(B_MENU_BACKGROUND_COLOR));
	SetDrawingMode(B_OP_OVER);
	BRegion clip(text);
	ConstrainClippingRegion(&clip);
	float x = text.left + 3;
	if (width > text.Width() - 4) {
		// Round and round, with a gap between the ends
		float loop = width + kScrollGap;
		x -= fmodf(fScroll, loop);
		DrawString(fTitle.String(), BPoint(x + loop, y));
	}
	DrawString(fTitle.String(), BPoint(x, y));
	ConstrainClippingRegion(NULL);
	SetDrawingMode(B_OP_COPY);
}


void
DeskbarVU::_Subscribe()
{
	BMessenger app(kAppSignature);
	if (!app.IsValid())
		return;
	BMessage subscribe(kMsgMeterSubscribe);
	subscribe.AddMessenger("meter", BMessenger(this));
	app.SendMessage(&subscribe, (BHandler*)NULL, 0);
}


void
DeskbarVU::_ShowMenu(BPoint where)
{
	bool running = be_roster->IsRunning(kAppSignature);

	BPopUpMenu* menu = new BPopUpMenu("PowerPlay", false, false);
	menu->SetFont(be_plain_font);

	BMenuItem* item = new BMenuItem(fPlaying ? "Pause" : "Play",
		new BMessage(kMsgPlayPause));
	item->SetEnabled(running);
	menu->AddItem(item);
	item = new BMenuItem("Stop", new BMessage(kMsgStop));
	item->SetEnabled(running);
	menu->AddItem(item);
	item = new BMenuItem("Previous", new BMessage(kMsgPrevious));
	item->SetEnabled(running);
	menu->AddItem(item);
	item = new BMenuItem("Next", new BMessage(kMsgNext));
	item->SetEnabled(running);
	menu->AddItem(item);
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem("Show PowerPlay",
		new BMessage(kMsgShowWindow)));
	menu->AddSeparatorItem();
	menu->AddItem(new BMenuItem("Remove from Deskbar",
		new BMessage(kMsgRemoveReplicant)));

	menu->SetTargetForItems(this);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(where, true, true, true);
}


#ifdef APP_VOS
// The add-on's entry point (obj/PowerPlayDeskbar, packaged in
// /system/add-ons/PowerPlay): BDeskbar::AddItem(entry_ref*) loads it.
extern "C" _EXPORT BView*
instantiate_deskbar_item(float maxWidth, float maxHeight)
{
	return new DeskbarVU();
}
#endif
