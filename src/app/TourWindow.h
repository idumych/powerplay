/*
 * PowerPlay — a guided tour of what's new: radio the BeOS way.
 *
 * A welcome page (Skip, or a groovy button to start), then a page per
 * feature, most with a button that shows it happening.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#ifndef POWERPLAY_TOUR_WINDOW_H
#define POWERPLAY_TOUR_WINDOW_H

// Sends the app kMsgTourDone with "don't show" (bool) when it closes.
void ShowTourWindow(bool dontShowAgain);

#endif	// POWERPLAY_TOUR_WINDOW_H
