/*
 * PowerPlay — asks for a URL to play (a remote file or a radio stream).
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#include "UrlWindow.h"

#include <Application.h>
#include <Button.h>
#include <LayoutBuilder.h>
#include <TextControl.h>
#include <Window.h>

#include "Constants.h"


static const uint32 kMsgOpenClicked = 'UrOp';


class UrlWindow : public BWindow {
public:
	UrlWindow()
		:
		BWindow(BRect(0, 0, 400, 80), "Open URL", B_TITLED_WINDOW,
			B_NOT_ZOOMABLE | B_NOT_V_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
				| B_CLOSE_ON_ESCAPE)
	{
		fUrl = new BTextControl("url", "URL:", "", NULL);
		fUrl->SetExplicitMinSize(BSize(be_plain_font->StringWidth("m") * 36,
			B_SIZE_UNSET));
		BButton* open = new BButton("open", "Open",
			new BMessage(kMsgOpenClicked));
		BButton* cancel = new BButton("cancel", "Cancel",
			new BMessage(B_QUIT_REQUESTED));

		BLayoutBuilder::Group<>(this, B_VERTICAL)
			.SetInsets(B_USE_WINDOW_SPACING)
			.Add(fUrl)
			.AddGroup(B_HORIZONTAL)
				.AddGlue()
				.Add(cancel)
				.Add(open)
			.End();
		SetDefaultButton(open);
		fUrl->MakeFocus();
		CenterOnScreen();
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what != kMsgOpenClicked) {
			BWindow::MessageReceived(message);
			return;
		}
		BMessage open(kMsgOpenUrl);
		open.AddString("url", fUrl->Text());
		be_app->PostMessage(&open);
		Quit();
	}

private:
	BTextControl*	fUrl;
};


void
ShowUrlWindow()
{
	(new UrlWindow())->Show();
}
