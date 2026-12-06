// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell


#pragma once

void getSafeAreaInsets(void * component, float & top, float & bottom, float & left, float & right);


#if JUCE_MAC

void disableAppNap();

// SonobusTW (TW137): run a script in a web page shown by WebBrowserComponent
// (nsview = its NSViewComponent's getView()); false if it isn't a web view
bool twRunJavascript (void * nsview, const char * js);
// SonobusTW (TW174b): keep the page drawing while its window is covered; false if it couldn't
bool twKeepWebViewAwake (void * nsview);
bool twSetWebViewUserAgent (void * nsview, const char * userAgent);   // TW184
bool twSnapshotWebView (void * nsview, const char * pngPath);   // test copies: a picture of what the page shows
bool twLoadWebViewURL (void * nsview, const char * url);              // TW184: loads the address exactly as given

#endif

#if JUCE_IOS
bool urlBookmarkToBinaryData(void * bookmark, const void * & retdata, size_t & retsize);

void *binaryDataToUrlBookmark(const void * data, size_t size);

juce::URL generateUpdatedURL (juce::URL& urlToUse);

#endif
