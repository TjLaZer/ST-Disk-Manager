// Shared declarations of the Mac version - by TjLaZer 2026
#pragma once
#if defined(GNUSTEP)
#include <AppKit/AppKit.h>
#elif defined(REAL_COCOA)
#import <Cocoa/Cocoa.h>
#import <ImageIO/ImageIO.h>
#else
#include "cocoa_min.h"
#endif
#ifdef GNUSTEP
#define NSEventModifierFlagShift NSShiftKeyMask
#define NSEventModifierFlagCommand NSCommandKeyMask
#define NSEventModifierFlagOption NSAlternateKeyMask
#define NSEventModifierFlagControl NSControlKeyMask
#define NSLineCapStyleRound NSRoundLineCapStyle
#define NSLineJoinStyleRound NSRoundLineJoinStyle
#endif
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "../src/disk.h"
#include "../src/media.h"
#include "../src/resource.h"
enum Kind { K_UP, K_FOLDER, K_PROG, K_PIC, K_TEXT, K_SOUND, K_ARC, K_DATA };
enum Art { A_NEW, A_OPEN, A_SAVE, A_ADD, A_EXTRACT, A_FOLDER, A_DELETE, A_VIEW, A_EDIT, A_UNPACK, A_PICTURE, A_BOOT, A_CHECK, A_TEST, A_FILEPROG, A_FILEPIC, A_FILETEXT, A_FILESOUND, A_FILEARC, A_FILEDATA, A_UP, A_DISK, A_ADDDIR, A_FLOPPY, A_MENU };
void drawArt(Art a, double x, double y, double size, bool on = true, bool flip = true);   // into a flipped view
Art artFor(Kind k);
