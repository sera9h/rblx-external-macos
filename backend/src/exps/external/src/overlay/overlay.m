#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <ApplicationServices/ApplicationServices.h>
#include <os/lock.h>
#include <stdatomic.h>
#include <stdint.h>
#include <sys/types.h>
#include <unistd.h>

// worker thread: memory reads, projection, window queries
// main thread: draws the latest snapshot on the display link

bool updateOverlay(uintptr_t base);
float frameWidth(void);
float frameHeight(void);
void drawFrames(NSRect bounds);
void drawFov(NSRect bounds, NSPoint mouse);
void drawRadar(NSRect bounds);
bool radarContainsPoint(NSRect bounds, NSPoint point);
void radarPinch(CGFloat magnification);
void radarScrollZoom(CGFloat deltaY);
void radarMouseDown(NSRect bounds, NSPoint point);
void radarMouseDragged(CGFloat dx, CGFloat dy);
void radarMouseUp(void);
bool useRbx(void* rbx);
bool rbxOverlayVisible(void* rbx);
bool streamerMode(void);
pid_t rbxPid(void);
uintptr_t rbxBase(void);

// state shared between the worker and the main thread
typedef struct {
    os_unfair_lock lock;
    bool attached;      // roblox client ready
    bool haveWindow;    // roblox window found
    bool needsOrder;    // our panel is not above roblox anymore
    pid_t pid;
    CGRect window;      // roblox window in CG (top-left origin) coordinates
    CGWindowID windowId;
    float frameW;
    float frameH;
} Shared;

static bool rbxWindowCG(pid_t pid, CGRect* out, CGWindowID* id) {
    NSArray* windows = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
    CGRect best = CGRectZero;
    CGWindowID bestId = kCGNullWindowID;

    for (NSDictionary* info in windows) {
        if ([info[(__bridge NSString*)kCGWindowOwnerPID] intValue] != pid)
            continue;
        if ([info[(__bridge NSString*)kCGWindowLayer] intValue] != 0)
            continue;

        CGRect rect = CGRectZero;
        if (!CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)info[(__bridge NSString*)kCGWindowBounds], &rect))
            continue;
        if (rect.size.width * rect.size.height > best.size.width * best.size.height) {
            best = rect;
            bestId = [info[(__bridge NSString*)kCGWindowNumber] unsignedIntValue];
        }
    }

    if (best.size.width < 100 || best.size.height < 100)
        return false;

    *out = best;
    if (id)
        *id = bestId;
    return true;
}

bool rbxWindow(pid_t pid, NSRect* out, CGWindowID* id) {
    CGRect best;
    if (!rbxWindowCG(pid, &best, id))
        return false;
    NSScreen* primary = [NSScreen screens].firstObject;
    if (!primary)
        return false;
    *out = NSMakeRect(best.origin.x, NSMaxY(primary.frame) - CGRectGetMaxY(best), best.size.width, best.size.height);
    return true;
}

static bool aboveRbx(CGWindowID panel, CGWindowID rbx) {
    NSArray* windows = CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID));
    NSUInteger panelIndex = NSNotFound;
    NSUInteger rbxIndex = NSNotFound;

    for (NSUInteger i = 0; i < windows.count; i++) {
        CGWindowID id = [windows[i][(__bridge NSString*)kCGWindowNumber] unsignedIntValue];
        if (id == panel)
            panelIndex = i;
        if (id == rbx)
            rbxIndex = i;
    }

    // our panel is hidden while roblox isn't focused, so "not found" just means "not ordered yet"
    return panelIndex != NSNotFound && rbxIndex != NSNotFound && panelIndex < rbxIndex;
}

static double now(void) {
    return CACurrentMediaTime();
}

@interface Panel : NSPanel
@end

@implementation Panel
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

@interface View : NSView
@property void* rbx;
@end

@implementation View

- (BOOL)isOpaque { return NO; }
- (BOOL)isFlipped { return YES; }
- (BOOL)wantsUpdateLayer { return NO; }

- (void)drawRect:(NSRect)dirtyRect {
    if (!useRbx(self.rbx))
        return;
    [[NSColor clearColor] setFill];
    NSRectFillUsingOperation(self.bounds, NSCompositingOperationCopy);
    drawFrames(self.bounds);
    NSPoint mouse = [self.window convertPointFromScreen:[NSEvent mouseLocation]];
    drawFov(self.bounds, [self convertPoint:mouse fromView:nil]);
    drawRadar(self.bounds);
}

@end

// drives redraws from the display link (or a timer on macOS < 14)
@interface Ticker : NSObject
@property (copy) void (^block)(void);
- (void)tick:(id)sender;
@end

@implementation Ticker
- (void)tick:(id)sender { if (self.block) self.block(); }
@end

static void startWorker(void* rbx, Shared* shared, CGWindowID panelId) {
    [NSThread detachNewThreadWithBlock:^{
        [NSThread currentThread].name = @"seraph.overlay";
        [NSThread currentThread].qualityOfService = NSQualityOfServiceUserInteractive;

        const double interval = 1.0 / 144.0; // sample roblox a bit faster than it renders
        const double windowInterval = 0.2;
        double nextWindow = 0;
        double next = now();

        while (true) {
            @autoreleasepool {
                if (!useRbx(rbx)) {
                    os_unfair_lock_lock(&shared->lock);
                    shared->attached = false;
                    shared->haveWindow = false;
                    os_unfair_lock_unlock(&shared->lock);
                    usleep(50000);
                    next = now();
                    continue;
                }

                pid_t pid = rbxPid();
                double t = now();

                if (t >= nextWindow) {
                    CGRect rect = CGRectZero;
                    CGWindowID id = kCGNullWindowID;
                    bool found = rbxWindowCG(pid, &rect, &id);
                    bool order = found && !aboveRbx(panelId, id);
                    os_unfair_lock_lock(&shared->lock);
                    shared->haveWindow = found;
                    shared->window = rect;
                    shared->windowId = id;
                    shared->needsOrder = shared->needsOrder || order;
                    os_unfair_lock_unlock(&shared->lock);
                    nextWindow = t + windowInterval;
                }

                bool show = updateOverlay(rbxBase());
                float w = show ? frameWidth() : 0;
                float h = show ? frameHeight() : 0;

                os_unfair_lock_lock(&shared->lock);
                shared->attached = true;
                shared->pid = pid;
                shared->frameW = w;
                shared->frameH = h;
                os_unfair_lock_unlock(&shared->lock);

                if (!show) {
                    // nothing to draw: poll slowly
                    usleep(30000);
                    next = now();
                    continue;
                }

                next += interval;
                double wait = next - now();
                if (wait > 0)
                    usleep((useconds_t)(wait * 1e6));
                else if (wait < -interval)
                    next = now();
            }
        }
    }];
}

int start(void* rbx) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];

        NSRect initial = NSMakeRect(0, 0, 100, 100);
        useRbx(rbx);
        rbxWindow(rbxPid(), &initial, NULL);

        Panel* panel = [[Panel alloc] initWithContentRect:initial styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
        panel.opaque = NO;
        panel.backgroundColor = [NSColor clearColor];
        panel.hasShadow = NO;
        panel.ignoresMouseEvents = YES;
        panel.hidesOnDeactivate = NO;
        panel.level = NSFloatingWindowLevel - 1;
        panel.animationBehavior = NSWindowAnimationBehaviorNone;
        panel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorIgnoresCycle;

        View* view = [[View alloc] initWithFrame:panel.contentView.bounds];
        view.rbx = rbx;
        view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        view.wantsLayer = YES;
        view.layerContentsRedrawPolicy = NSViewLayerContentsRedrawOnSetNeedsDisplay;
        panel.contentView = view;

        Shared* shared = calloc(1, sizeof(Shared));
        shared->lock = OS_UNFAIR_LOCK_INIT;
        startWorker(rbx, shared, (CGWindowID)panel.windowNumber);

        __block NSPoint lastDrag = NSZeroPoint;
        NSPoint (^radarPoint)(void) = ^{
            NSPoint screen = [NSEvent mouseLocation];
            return [view convertPoint:[panel convertPointFromScreen:screen] fromView:nil];
        };

        [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown handler:^(NSEvent* event) {
            if (!panel.isVisible || !rbxOverlayVisible(rbx) || !useRbx(rbx))
                return;
            NSPoint local = radarPoint();
            lastDrag = local;
            radarMouseDown(view.bounds, local);
        }];
        [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDragged handler:^(NSEvent* event) {
            if (!panel.isVisible || !rbxOverlayVisible(rbx) || !useRbx(rbx))
                return;
            NSPoint local = radarPoint();
            radarMouseDragged(local.x - lastDrag.x, local.y - lastDrag.y);
            lastDrag = local;
        }];
        [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseUp handler:^(NSEvent* event) {
            radarMouseUp();
        }];
        [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskMagnify handler:^(NSEvent* event) {
            if (!panel.isVisible || !rbxOverlayVisible(rbx) || !useRbx(rbx))
                return;
            if (!radarContainsPoint(view.bounds, radarPoint()))
                return;
            radarPinch(event.magnification);
        }];
        [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskScrollWheel handler:^(NSEvent* event) {
            if (!panel.isVisible || !rbxOverlayVisible(rbx) || !useRbx(rbx))
                return;
            if (!radarContainsPoint(view.bounds, radarPoint()))
                return;
            CGFloat dy = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY : event.deltaY * 4.0;
            radarScrollZoom(dy);
        }];

        Ticker* ticker = [Ticker new];
        ticker.block = ^{
            // streamer mode: keep the overlay out of screen recordings and screenshots
            NSWindowSharingType sharing = streamerMode() ? NSWindowSharingNone : NSWindowSharingReadOnly;
            if (panel.sharingType != sharing)
                panel.sharingType = sharing;

            os_unfair_lock_lock(&shared->lock);
            Shared state = *shared;
            shared->needsOrder = false;
            os_unfair_lock_unlock(&shared->lock);

            if (!state.attached || !state.haveWindow || !rbxOverlayVisible(rbx) ||
                NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier != state.pid) {
                if (panel.isVisible)
                    [panel orderOut:nil];
                return;
            }

            NSScreen* primary = [NSScreen screens].firstObject;
            if (!primary)
                return;

            CGRect r = state.window;
            NSRect content = NSMakeRect(r.origin.x, NSMaxY(primary.frame) - CGRectGetMaxY(r), r.size.width, r.size.height);
            if (state.frameW > 0)
                content.size.height = state.frameH * content.size.width / state.frameW;
            if (!NSEqualRects(panel.frame, content))
                [panel setFrame:content display:NO];
            if (panel.level != NSFloatingWindowLevel - 1)
                panel.level = NSFloatingWindowLevel - 1;
            if (!panel.isVisible || state.needsOrder)
                [panel orderFrontRegardless];
            [view setNeedsDisplay:YES];
        };

        // slow timer handles show/hide/position, the display link handles redraws
        NSTimer* manager = [NSTimer timerWithTimeInterval:1.0 / 15 target:ticker selector:@selector(tick:) userInfo:nil repeats:YES];
        [[NSRunLoop mainRunLoop] addTimer:manager forMode:NSRunLoopCommonModes];

        if (@available(macOS 14.0, *)) {
            CADisplayLink* link = [view displayLinkWithTarget:ticker selector:@selector(tick:)];
            [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
            objc_setAssociatedObject(panel, "seraph.link", link, OBJC_ASSOCIATION_RETAIN);
        } else {
            NSTimer* timer = [NSTimer timerWithTimeInterval:1.0 / 120 target:ticker selector:@selector(tick:) userInfo:nil repeats:YES];
            timer.tolerance = 0;
            [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
        }
        objc_setAssociatedObject(panel, "seraph.ticker", ticker, OBJC_ASSOCIATION_RETAIN);
        // keep the panel alive
        objc_setAssociatedObject(NSApp, (__bridge const void*)panel, panel, OBJC_ASSOCIATION_RETAIN);
    }

    return 0;
}
