// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
#import <AppKit/AppKit.h>
// Asks the window's own view to draw itself into a picture (no screen recording involved).
bool captureWindow(void* nativeView, const char* path) {
    @autoreleasepool {
        NSView* v = (NSView*) nativeView; if (v == nil) return false;
        NSBitmapImageRep* rep = [v bitmapImageRepForCachingDisplayInRect: v.bounds]; if (rep == nil) return false;
        [v cacheDisplayInRect: v.bounds toBitmapImageRep: rep];
        return [[rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}] writeToFile: [NSString stringWithUTF8String: path] atomically: YES];
    }
}
