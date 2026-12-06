// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2020 Jesse Chappell


#include "CrossPlatformUtils.h"

#include <juce_core/system/juce_TargetPlatform.h>

#if JUCE_MAC


//#import <Foundation/Foundation.h>

#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

bool twRunJavascript (void * nsview, const char * js)
{
    id v = (__bridge id) nsview;
    if (v == nil || ! [v isKindOfClass: [WKWebView class]]) return false;
    [(WKWebView *) v evaluateJavaScript: [NSString stringWithUTF8String: js] completionHandler: nil];
    return true;
}


// SonobusTW (TW174b): keep a web page drawing while its window is covered by other windows
// (otherwise the page counts as hidden and the Lounge chart viewer waits to draw); true if done
bool twKeepWebViewAwake (void * nsview)
{
    id v = (__bridge id) nsview;
    if (v == nil || ! [v isKindOfClass: [WKWebView class]]) return false;
    SEL sel = NSSelectorFromString(@"_setWindowOcclusionDetectionEnabled:");
    if (! [v respondsToSelector: sel]) return false;
    void (*setter)(id, SEL, BOOL) = (void (*)(id, SEL, BOOL)) [v methodForSelector: sel];
    setter(v, sel, NO);
    return true;
}


// TW184: how the web view names itself to websites (Google Docs refuses an unnamed web view:
// "This browser version is no longer supported")
bool twSetWebViewUserAgent (void * nsview, const char * userAgent)
{
    id v = (__bridge id) nsview;
    if (v == nil || ! [v isKindOfClass: [WKWebView class]]) return false;
    ((WKWebView *) v).customUserAgent = [NSString stringWithUTF8String: userAgent];
    return true;
}

// TW184: load an address exactly as given (JUCE's goToURL re-escapes every "%")
// test copies: saves a picture of what the web view really shows (a png)
bool twSnapshotWebView (void * nsview, const char * pngPath)
{
    id v = (__bridge id) nsview;
    if (v == nil || ! [v isKindOfClass: [WKWebView class]]) return false;
    NSString * path = [NSString stringWithUTF8String: pngPath];
    [(WKWebView *) v takeSnapshotWithConfiguration: nil completionHandler: ^(NSImage * img, NSError * err) {
        if (img == nil) { NSLog(@"snapshot failed %@", err); return; }
        CGImageRef cg = [img CGImageForProposedRect: nil context: nil hints: nil];
        if (cg == nil) return;
        NSBitmapImageRep * rep = [[NSBitmapImageRep alloc] initWithCGImage: cg];
        [[rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}] writeToFile: path atomically: YES];
    }];
    return true;
}

bool twLoadWebViewURL (void * nsview, const char * url)
{
    id v = (__bridge id) nsview;
    if (v == nil || ! [v isKindOfClass: [WKWebView class]]) return false;
    NSURL * u = [NSURL URLWithString: [NSString stringWithUTF8String: url]];
    if (u == nil) return false;
    [(WKWebView *) v loadRequest: [NSURLRequest requestWithURL: u]];
    return true;
}

void getSafeAreaInsets(void * component, float & top, float & bottom, float & left, float & right)
{
    top = bottom = left = right = 0;
}


void disableAppNap() {
    // Does the App Nap API even exist on this Mac?
    if ([[NSProcessInfo processInfo] respondsToSelector:@selector(beginActivityWithOptions:reason:)]) {
        // If the API exists, then disable App Nap...

        // From NSProcessInfo.h:
        // NSActivityIdleSystemSleepDisabled = (1ULL << 20),
        // NSActivityUserInitiated = (0x00FFFFFFULL | NSActivityIdleSystemSleepDisabled),
        // NSActivityLatencyCritical = 0xFF00000000ULL

        uint64_t options = (0x00FFFFFFULL | (1ULL << 20)) | 0xFF00000000ULL;

        // NSActivityLatencyCritical | NSActivityUserInitiated
        [[NSProcessInfo processInfo] beginActivityWithOptions:options
                                                       reason:@"avoiding audio hiccups and reducing latency"];
    }
}

#endif
