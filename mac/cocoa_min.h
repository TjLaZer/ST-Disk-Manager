// The small part of Cocoa this program uses, declared here so the Mac app can be
// cross-compiled without Apple's SDK. On a Mac, build with -DREAL_COCOA instead.
#pragma once
#include <objc/objc.h>
#include <cstdint>
#include <cstddef>
#define YES_ YES
typedef unsigned short unichar; typedef long NSInteger; typedef unsigned long NSUInteger; typedef double CGFloat; typedef double NSTimeInterval;
struct CGPoint { CGFloat x, y; }; struct CGSize { CGFloat width, height; }; struct CGRect { CGPoint origin; CGSize size; };
typedef CGPoint NSPoint; typedef CGSize NSSize; typedef CGRect NSRect; typedef struct _NSRange { NSUInteger location, length; } NSRange;
static inline NSRect NSMakeRect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return { { x, y }, { w, h } }; }
static inline NSPoint NSMakePoint(CGFloat x, CGFloat y) { return { x, y }; } static inline NSSize NSMakeSize(CGFloat w, CGFloat h) { return { w, h }; } static inline NSRange NSMakeRange(NSUInteger l, NSUInteger n) { return { l, n }; }
static inline BOOL NSPointInRect(NSPoint p, NSRect r) { return p.x >= r.origin.x && p.x < r.origin.x + r.size.width && p.y >= r.origin.y && p.y < r.origin.y + r.size.height; }
enum : NSInteger { NSNotFound = 0x7fffffffffffffffL };
typedef NSInteger NSApplicationActivationPolicy, NSTableViewStyle, NSWindowTabbingMode; typedef const struct __CFData* CFDataRef; typedef const struct __CFDictionary* CFDictionaryRef;
typedef NSUInteger NSTableViewColumnAutoresizingStyle, NSButtonType, NSBezelStyle, NSImageInterpolation, NSCompositingOperation, NSBorderType;
enum { NSUTF8StringEncoding = 4, NSBackingStoreBuffered = 2 };
enum : NSUInteger { NSWindowStyleMaskTitled = 1, NSWindowStyleMaskClosable = 2, NSWindowStyleMaskMiniaturizable = 4, NSWindowStyleMaskResizable = 8 };
enum : NSUInteger { NSEventModifierFlagShift = 1 << 17, NSEventModifierFlagControl = 1 << 18, NSEventModifierFlagOption = 1 << 19, NSEventModifierFlagCommand = 1 << 20 };
enum : NSUInteger { NSViewMinXMargin = 1, NSViewWidthSizable = 2, NSViewMaxXMargin = 4, NSViewMinYMargin = 8, NSViewHeightSizable = 16, NSViewMaxYMargin = 32 };
enum : NSUInteger { NSDragOperationNone = 0, NSDragOperationCopy = 1, NSDragOperationMove = 16 }; typedef NSUInteger NSDragOperation;
enum : NSUInteger { NSTableViewDropOn = 0, NSTableViewDropAbove = 1 }; typedef NSUInteger NSTableViewDropOperation;
enum : NSUInteger { NSTrackingMouseEnteredAndExited = 1, NSTrackingMouseMoved = 2, NSTrackingActiveInKeyWindow = 0x20, NSTrackingInVisibleRect = 0x200 };
#if defined(__x86_64__)
enum : NSUInteger { NSTextAlignmentLeft = 0, NSTextAlignmentRight = 1, NSTextAlignmentCenter = 2 };
#else
enum : NSUInteger { NSTextAlignmentLeft = 0, NSTextAlignmentCenter = 1, NSTextAlignmentRight = 2 };
#endif
enum : NSUInteger { NSLineBreakByWordWrapping = 0, NSLineBreakByTruncatingTail = 4 };
enum : NSInteger { NSOffState = 0, NSOnState = 1, NSMixedState = -1, NSAlertFirstButtonReturn = 1000, NSModalResponseOK = 1 };
enum : NSUInteger { NSLineCapStyleRound = 1, NSLineJoinStyleRound = 1 };
enum : NSUInteger { NSTerminateCancel = 0, NSTerminateNow = 1 }; typedef NSUInteger NSApplicationTerminateReply;
enum : NSInteger { NSApplicationActivationPolicyRegular = 0 };
@class NSString, NSEvent, NSMenu, NSWindow, NSView, NSNotification, NSPasteboard, NSArray, NSTableView, NSTableColumn, NSIndexSet, NSData, NSColor, NSFont, NSDictionary, NSMenuItem, NSTextContainer, NSUndoManager, NSImage, NSCursor;
struct _NSZone;
@protocol NSObject @end
__attribute__((objc_root_class)) @interface NSObject <NSObject> { Class isa; }
+ (id)alloc; + (id)new; + (Class)class; - (id)init; - (id)retain; - (oneway void)release; - (id)autorelease; - (void)dealloc; - (BOOL)respondsToSelector:(SEL)s; - (id)performSelector:(SEL)s withObject:(id)o; - (void)performSelector:(SEL)s withObject:(id)o afterDelay:(NSTimeInterval)t; - (void)performSelector:(SEL)s withObject:(id)o afterDelay:(NSTimeInterval)t inModes:(NSArray*)m; - (BOOL)isKindOfClass:(Class)c; - (BOOL)isEqual:(id)o; @end
@interface NSAutoreleasePool : NSObject - (void)drain; @end
@interface NSString : NSObject + (id)string; + (id)stringWithUTF8String:(const char*)s; - (id)initWithBytes:(const void*)b length:(NSUInteger)n encoding:(NSUInteger)e; - (const char*)UTF8String; - (NSUInteger)length; - (unichar)characterAtIndex:(NSUInteger)i; - (NSString*)precomposedStringWithCanonicalMapping; - (NSSize)sizeWithAttributes:(NSDictionary*)a; - (void)drawAtPoint:(NSPoint)p withAttributes:(NSDictionary*)a; - (void)drawInRect:(NSRect)r withAttributes:(NSDictionary*)a; - (NSRange)rangeOfString:(NSString*)s options:(NSUInteger)o range:(NSRange)r; - (BOOL)isEqualToString:(NSString*)s; @end
@interface NSMutableAttributedString : NSObject - (id)initWithString:(NSString*)s attributes:(NSDictionary*)a; - (void)addAttribute:(NSString*)n value:(id)v range:(NSRange)r; - (void)drawAtPoint:(NSPoint)p; @end
@interface NSNumber : NSObject + (id)numberWithInt:(int)i; - (int)intValue; + (id)numberWithBool:(BOOL)b; @end
@interface NSData : NSObject + (id)dataWithBytes:(const void*)b length:(NSUInteger)n; - (const void*)bytes; - (NSUInteger)length; @end
@interface NSArray : NSObject + (id)arrayWithObject:(id)o; + (id)arrayWithObjects:(id)o, ... __attribute__((sentinel)); - (NSUInteger)count; - (id)objectAtIndex:(NSUInteger)i; @end
@interface NSMutableArray : NSArray + (id)array; - (void)addObject:(id)o; @end
@interface NSDictionary : NSObject + (id)dictionaryWithObjectsAndKeys:(id)o, ... __attribute__((sentinel)); @end
@interface NSIndexSet : NSObject + (id)indexSetWithIndex:(NSUInteger)i; + (id)indexSetWithIndexesInRange:(NSRange)r; + (id)indexSet; - (NSUInteger)firstIndex; - (NSUInteger)indexGreaterThanIndex:(NSUInteger)i; - (NSUInteger)count; @end
@interface NSURL : NSObject - (NSString*)path; @end
@interface NSNotification : NSObject - (id)object; @end
@interface NSNotificationCenter : NSObject + (id)defaultCenter; - (void)addObserver:(id)o selector:(SEL)s name:(NSString*)n object:(id)x; @end
@interface NSUserDefaults : NSObject + (id)standardUserDefaults; - (NSString*)stringForKey:(NSString*)k; - (void)setObject:(id)v forKey:(NSString*)k; - (BOOL)synchronize; @end
@interface NSFileManager : NSObject + (id)defaultManager; - (BOOL)removeItemAtPath:(NSString*)p error:(id*)e; @end
@interface NSProcessInfo : NSObject + (id)processInfo; - (NSArray*)arguments; - (id)beginActivityWithOptions:(uint64_t)o reason:(NSString*)r; - (void)endActivity:(id)a; @end
@interface NSUndoManager : NSObject - (void)undo; - (void)redo; - (BOOL)canUndo; - (BOOL)canRedo; @end
@interface NSColor : NSObject + (id)colorWithCalibratedRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a; + (id)windowBackgroundColor; + (id)controlTextColor; + (id)disabledControlTextColor; + (id)textColor; + (id)textBackgroundColor; + (id)gridColor; - (void)set; @end
@interface NSFont : NSObject + (id)fontWithName:(NSString*)n size:(CGFloat)s; + (id)systemFontOfSize:(CGFloat)s; + (id)boldSystemFontOfSize:(CGFloat)s; + (id)userFixedPitchFontOfSize:(CGFloat)s; @end
@interface NSMutableParagraphStyle : NSObject - (void)setAlignment:(NSUInteger)a; - (void)setLineBreakMode:(NSUInteger)m; @end
@interface NSBezierPath : NSObject + (id)bezierPath; - (void)moveToPoint:(NSPoint)p; - (void)lineToPoint:(NSPoint)p; - (void)curveToPoint:(NSPoint)p controlPoint1:(NSPoint)a controlPoint2:(NSPoint)b; - (void)closePath; - (void)fill; - (void)stroke; - (void)setLineWidth:(CGFloat)w; - (void)setLineCapStyle:(NSUInteger)s; - (void)setLineJoinStyle:(NSUInteger)s; - (void)appendBezierPathWithOvalInRect:(NSRect)r; - (void)appendBezierPathWithRect:(NSRect)r; - (void)addClip; @end
@interface NSAffineTransform : NSObject + (id)transform; - (void)translateXBy:(CGFloat)x yBy:(CGFloat)y; - (void)scaleBy:(CGFloat)s; - (void)scaleXBy:(CGFloat)x yBy:(CGFloat)y; - (void)concat; @end
@interface NSGraphicsContext : NSObject + (id)currentContext; + (void)saveGraphicsState; + (void)restoreGraphicsState; - (void)setImageInterpolation:(NSUInteger)i; @end
@interface NSBitmapImageRep : NSObject - (id)initWithBitmapDataPlanes:(unsigned char**)p pixelsWide:(NSInteger)w pixelsHigh:(NSInteger)h bitsPerSample:(NSInteger)b samplesPerPixel:(NSInteger)s hasAlpha:(BOOL)a isPlanar:(BOOL)pl colorSpaceName:(NSString*)c bytesPerRow:(NSInteger)r bitsPerPixel:(NSInteger)bp; - (unsigned char*)bitmapData; - (NSInteger)bytesPerRow; - (BOOL)drawInRect:(NSRect)r; - (void)setSize:(NSSize)s; @end
@interface NSImage : NSObject - (id)initWithSize:(NSSize)s; - (void)addRepresentation:(id)r; - (void)lockFocus; - (void)unlockFocus; - (void)drawInRect:(NSRect)r fromRect:(NSRect)f operation:(NSUInteger)o fraction:(CGFloat)a respectFlipped:(BOOL)y hints:(id)h; + (id)imageNamed:(NSString*)n; @end
@interface NSCursor : NSObject + (id)resizeLeftRightCursor; + (id)crosshairCursor; @end
@interface NSSound : NSObject - (id)initWithData:(NSData*)d; - (BOOL)play; - (BOOL)stop; @end
@interface NSResponder : NSObject - (void)keyDown:(NSEvent*)e; - (void)mouseDown:(NSEvent*)e; - (void)interpretKeyEvents:(NSArray*)a; - (void)cancelOperation:(id)s; - (void)complete:(id)s; @end
typedef NSUInteger NSEventType;
@interface NSEvent : NSObject - (NSString*)characters; - (NSString*)charactersIgnoringModifiers; - (NSUInteger)modifierFlags; - (NSPoint)locationInWindow; - (NSInteger)clickCount; + (NSEvent*)otherEventWithType:(NSUInteger)t location:(NSPoint)p modifierFlags:(NSUInteger)f timestamp:(NSTimeInterval)m windowNumber:(NSInteger)w context:(id)c subtype:(short)u data1:(NSInteger)a data2:(NSInteger)b; @end
@interface NSTrackingArea : NSObject - (id)initWithRect:(NSRect)r options:(NSUInteger)o owner:(id)w userInfo:(id)i; @end
@interface NSView : NSResponder - (id)initWithFrame:(NSRect)r; - (NSRect)bounds; - (NSRect)frame; - (void)setFrame:(NSRect)r; - (void)setFrameSize:(NSSize)s; - (NSRect)visibleRect; - (void)addSubview:(NSView*)v; - (void)setNeedsDisplay:(BOOL)y; - (NSPoint)convertPoint:(NSPoint)p fromView:(NSView*)v; - (NSWindow*)window; - (void)setAutoresizingMask:(NSUInteger)m; - (void)setAutoresizesSubviews:(BOOL)b; - (void)setHidden:(BOOL)b; - (BOOL)isHidden; - (BOOL)scrollRectToVisible:(NSRect)r; - (void)addTrackingArea:(NSTrackingArea*)a; - (void)registerForDraggedTypes:(NSArray*)a; - (void)setToolTip:(NSString*)s; - (void)addCursorRect:(NSRect)r cursor:(NSCursor*)c; - (void)resetCursorRects; - (void)setNextKeyView:(NSView*)v; - (BOOL)mouseDownCanMoveWindow; - (void)drawRect:(NSRect)r; - (void)resizeSubviewsWithOldSize:(NSSize)s; - (NSMenu*)menuForEvent:(NSEvent*)e; @end
@interface NSControl : NSView - (void)setTarget:(id)t; - (void)setAction:(SEL)a; - (void)setTag:(NSInteger)t; - (NSInteger)tag; - (void)setEnabled:(BOOL)b; - (BOOL)isEnabled; - (void)setFont:(NSFont*)f; - (void)setStringValue:(NSString*)s; - (NSString*)stringValue; - (NSInteger)integerValue; - (void)setIntegerValue:(NSInteger)i; - (id)cell; - (void)sizeToFit; @end
@interface NSCell : NSObject - (void)setLineBreakMode:(NSUInteger)m; - (void)setAlignment:(NSUInteger)a; - (void)setWraps:(BOOL)b; - (void)setScrollable:(BOOL)b; - (void)setSendsActionOnEndEditing:(BOOL)b; - (void)setFont:(NSFont*)f; - (void)setEditable:(BOOL)b; @end
@interface NSImageCell : NSCell @end
@interface NSButton : NSControl - (void)setTitle:(NSString*)s; - (void)setButtonType:(NSUInteger)t; - (void)setBezelStyle:(NSUInteger)b; - (void)setKeyEquivalent:(NSString*)k; - (NSInteger)state; - (void)setState:(NSInteger)s; - (void)setAllowsMixedState:(BOOL)b; - (void)performClick:(id)s; @end
@interface NSTextField : NSControl - (void)setEditable:(BOOL)b; - (void)setSelectable:(BOOL)b; - (void)setBordered:(BOOL)b; - (void)setBezeled:(BOOL)b; - (void)setDrawsBackground:(BOOL)b; - (void)setDelegate:(id)d; - (void)selectText:(id)s;  - (void)setAlignment:(NSUInteger)a; @end
@interface NSPopUpButton : NSButton - (id)initWithFrame:(NSRect)r pullsDown:(BOOL)p; - (void)addItemWithTitle:(NSString*)s; - (NSInteger)indexOfSelectedItem; - (void)selectItemAtIndex:(NSInteger)i; - (void)removeAllItems; @end
@interface NSSlider : NSControl - (void)setMinValue:(double)v; - (void)setMaxValue:(double)v; - (void)setDoubleValue:(double)v; - (double)doubleValue; - (void)setContinuous:(BOOL)b; @end
@interface NSSegmentedControl : NSControl - (void)setSegmentCount:(NSInteger)n; - (void)setLabel:(NSString*)s forSegment:(NSInteger)i; - (void)setWidth:(CGFloat)w forSegment:(NSInteger)i; - (NSInteger)selectedSegment; - (void)setSelectedSegment:(NSInteger)i; @end
@interface NSScrollView : NSView - (void)setDocumentView:(NSView*)v; - (void)setHasVerticalScroller:(BOOL)b; - (void)setHasHorizontalScroller:(BOOL)b; - (void)setBorderType:(NSUInteger)t; - (void)setAutohidesScrollers:(BOOL)b; - (NSSize)contentSize; - (void)setBackgroundColor:(NSColor*)c; - (void)setDrawsBackground:(BOOL)b; @end
@interface NSTextContainer : NSObject - (void)setContainerSize:(NSSize)s; - (void)setWidthTracksTextView:(BOOL)b; @end
@interface NSText : NSView - (void)setString:(NSString*)s; - (NSString*)string; - (void)setEditable:(BOOL)b; - (void)setSelectable:(BOOL)b; - (void)setRichText:(BOOL)b; - (void)setFont:(NSFont*)f; - (void)setTextColor:(NSColor*)c; - (NSRange)selectedRange; - (void)setSelectedRange:(NSRange)r; - (void)scrollRangeToVisible:(NSRange)r; - (BOOL)isEditable; - (void)setMinSize:(NSSize)s; - (void)setMaxSize:(NSSize)s; - (void)setVerticallyResizable:(BOOL)b; - (void)setHorizontallyResizable:(BOOL)b; - (void)setDelegate:(id)d; - (void)selectAll:(id)s; - (void)copy:(id)s; - (void)paste:(id)s; - (void)cut:(id)s; - (void)delete:(id)s; @end
@interface NSTextView : NSText - (NSTextContainer*)textContainer; - (void)setAllowsUndo:(BOOL)b; - (NSUndoManager*)undoManager; - (void)setTextContainerInset:(NSSize)s; - (void)setAutomaticQuoteSubstitutionEnabled:(BOOL)b; - (void)setAutomaticDashSubstitutionEnabled:(BOOL)b; - (void)setAutomaticTextReplacementEnabled:(BOOL)b; - (void)setAutomaticSpellingCorrectionEnabled:(BOOL)b; - (void)setContinuousSpellCheckingEnabled:(BOOL)b; @end
@interface NSTableColumn : NSObject - (id)initWithIdentifier:(NSString*)s; - (NSString*)identifier; - (void)setWidth:(CGFloat)w; - (void)setMinWidth:(CGFloat)w; - (void)setMaxWidth:(CGFloat)w; - (void)setEditable:(BOOL)b; - (void)setDataCell:(NSCell*)c; - (id)dataCell; - (id)headerCell; @end
@interface NSTableView : NSControl - (void)addTableColumn:(NSTableColumn*)c; - (void)setDataSource:(id)d; - (void)setDelegate:(id)d; - (void)reloadData; - (NSInteger)rowAtPoint:(NSPoint)p; - (NSIndexSet*)selectedRowIndexes; - (void)selectRowIndexes:(NSIndexSet*)i byExtendingSelection:(BOOL)b; - (void)deselectAll:(id)s; - (void)selectAll:(id)s; - (BOOL)isRowSelected:(NSInteger)r; - (void)scrollRowToVisible:(NSInteger)r; - (NSInteger)clickedRow; - (NSInteger)selectedRow; - (void)setDoubleAction:(SEL)s; - (void)setAllowsMultipleSelection:(BOOL)b; - (void)setAllowsColumnReordering:(BOOL)b; - (void)setRowHeight:(CGFloat)h; - (void)setUsesAlternatingRowBackgroundColors:(BOOL)b; - (void)setDropRow:(NSInteger)r dropOperation:(NSTableViewDropOperation)o; - (void)setDraggingSourceOperationMask:(NSDragOperation)m forLocal:(BOOL)l; - (void)setColumnAutoresizingStyle:(NSUInteger)s; - (void)setStyle:(NSInteger)s; - (void)setVerticalMotionCanBeginDrag:(BOOL)b; @end
@interface NSPasteboard : NSObject + (id)generalPasteboard; - (NSInteger)declareTypes:(NSArray*)t owner:(id)o; - (BOOL)setPropertyList:(id)p forType:(NSString*)t; - (id)propertyListForType:(NSString*)t; - (NSData*)dataForType:(NSString*)t; - (NSString*)availableTypeFromArray:(NSArray*)a; @end
@protocol NSDraggingInfo - (NSPasteboard*)draggingPasteboard; - (id)draggingSource; - (NSPoint)draggingLocation; @end
@interface NSMenu : NSObject - (id)initWithTitle:(NSString*)s; - (void)addItem:(NSMenuItem*)i; - (NSArray*)itemArray; - (void)removeItem:(NSMenuItem*)i; - (void)setDelegate:(id)d; - (void)setAutoenablesItems:(BOOL)b; - (BOOL)popUpMenuPositioningItem:(NSMenuItem*)i atLocation:(NSPoint)p inView:(NSView*)v; @end
@interface NSMenuItem : NSObject + (id)separatorItem; - (id)initWithTitle:(NSString*)t action:(SEL)a keyEquivalent:(NSString*)k; - (void)setKeyEquivalentModifierMask:(NSUInteger)m; - (void)setSubmenu:(NSMenu*)m; - (void)setTag:(NSInteger)t; - (NSInteger)tag; - (void)setTarget:(id)t; - (void)setState:(NSInteger)s; - (void)setTitle:(NSString*)s; - (SEL)action; - (void)setRepresentedObject:(id)o; - (id)representedObject; @end
@interface NSWindow : NSResponder - (id)initWithContentRect:(NSRect)r styleMask:(NSUInteger)s backing:(NSUInteger)b defer:(BOOL)d; - (void)setTitle:(NSString*)s; - (void)setContentView:(NSView*)v; - (NSView*)contentView; - (void)makeKeyAndOrderFront:(id)s; - (void)orderOut:(id)s; - (void)close; - (void)center; - (void)setDelegate:(id)d; - (void)setReleasedWhenClosed:(BOOL)b; - (void)setMinSize:(NSSize)s; - (BOOL)makeFirstResponder:(id)r; - (id)firstResponder; - (void)setAcceptsMouseMovedEvents:(BOOL)b; - (BOOL)setFrameAutosaveName:(NSString*)s; - (void)setDocumentEdited:(BOOL)b; - (void)setRepresentedFilename:(NSString*)s; - (CGFloat)backingScaleFactor; - (NSRect)frame; - (void)setFrameTopLeftPoint:(NSPoint)p; - (void)invalidateCursorRectsForView:(NSView*)v; - (void)setInitialFirstResponder:(NSView*)v; - (void)performClose:(id)s; - (id)delegate; - (void)setTabbingMode:(NSInteger)m; @end
@interface NSPanel : NSWindow @end
@interface NSSavePanel : NSPanel + (id)savePanel; - (void)setNameFieldStringValue:(NSString*)s; - (void)setAllowedFileTypes:(NSArray*)a; - (NSInteger)runModal; - (NSURL*)URL; - (void)setAccessoryView:(NSView*)v; - (void)setMessage:(NSString*)s; - (void)setPrompt:(NSString*)s; - (void)setCanCreateDirectories:(BOOL)b; - (void)setAllowsOtherFileTypes:(BOOL)b; @end
@interface NSOpenPanel : NSSavePanel + (id)openPanel; - (void)setCanChooseFiles:(BOOL)b; - (void)setCanChooseDirectories:(BOOL)b; - (void)setAllowsMultipleSelection:(BOOL)b; - (NSArray*)URLs; - (void)setTreatsFilePackagesAsDirectories:(BOOL)b; @end
@interface NSAlert : NSObject - (void)setMessageText:(NSString*)s; - (void)setInformativeText:(NSString*)s; - (NSButton*)addButtonWithTitle:(NSString*)s; - (NSInteger)runModal; @end
@interface NSApplication : NSResponder + (id)sharedApplication; - (void)setDelegate:(id)d; - (void)run; - (NSInteger)runModalForWindow:(NSWindow*)w; - (void)stopModalWithCode:(NSInteger)c; - (void)postEvent:(NSEvent*)e atStart:(BOOL)y; - (NSWindow*)modalWindow; - (void)setMainMenu:(NSMenu*)m; - (NSWindow*)keyWindow; - (void)terminate:(id)s; - (void)activateIgnoringOtherApps:(BOOL)b; - (BOOL)setActivationPolicy:(NSInteger)p; - (void)hide:(id)s; - (void)hideOtherApplications:(id)s; - (void)unhideAllApplications:(id)s; - (void)setServicesMenu:(NSMenu*)m; - (void)setWindowsMenu:(NSMenu*)m; - (void)replyToOpenOrPrint:(NSUInteger)r; @end
extern "C" {
extern NSApplication* NSApp; extern NSString *const NSDefaultRunLoopMode, *const NSModalPanelRunLoopMode; extern NSString *const NSFontAttributeName, *const NSForegroundColorAttributeName, *const NSParagraphStyleAttributeName, *const NSDeviceRGBColorSpace, *const NSCalibratedRGBColorSpace;
void NSRectFill(NSRect r); void NSBeep(void); NSString* NSTemporaryDirectory(void); void NSRectClip(NSRect r);
// pictures are read with ImageIO, which also applies a photo's rotation
typedef const void* CFTypeRef; typedef struct CGImageSource* CGImageSourceRef; typedef struct CGImage* CGImageRef; typedef struct CGContext* CGContextRef; typedef struct CGColorSpace* CGColorSpaceRef;
CGImageSourceRef CGImageSourceCreateWithData(CFTypeRef d, CFTypeRef o); CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef s, size_t i, CFTypeRef o); size_t CGImageGetWidth(CGImageRef i); size_t CGImageGetHeight(CGImageRef i); void CGImageRelease(CGImageRef i); void CFRelease(CFTypeRef r);
CGColorSpaceRef CGColorSpaceCreateWithName(CFTypeRef n); CGContextRef CGBitmapContextCreate(void* d, size_t w, size_t h, size_t bpc, size_t bpr, CGColorSpaceRef s, uint32_t info); void CGContextDrawImage(CGContextRef c, CGRect r, CGImageRef i); void CGContextRelease(CGContextRef c); void CGColorSpaceRelease(CGColorSpaceRef s); void CGContextSetRGBFillColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a); void CGContextFillRect(CGContextRef c, CGRect r);
extern NSString *const kCGImageSourceCreateThumbnailFromImageAlways, *const kCGImageSourceCreateThumbnailWithTransform, *const kCGImageSourceThumbnailMaxPixelSize, *const kCGColorSpaceSRGB;
}
@interface NSScreen : NSObject + (id)mainScreen; - (NSRect)visibleFrame; @end
