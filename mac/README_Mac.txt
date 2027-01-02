ST DISK MANAGER 1.5.2 FOR MAC - by TjLaZer 2026

Views, edits and copies files on Atari ST disk images. One app for both Intel
and Apple Silicon Macs. macOS 10.13 or newer (11 or newer on Apple Silicon).

FIRST START
Drag "ST Disk Manager" to Applications and open it. It is not signed with a paid
Apple certificate, so macOS stops it the first time:
- Older macOS: right-click the app, choose Open, then Open again.
- macOS 15 and newer: open it once, then go to System Settings, Privacy &
  Security, scroll down and press Open Anyway.

USING IT
- Opens .ST .MSA .DIM and .STX, also inside a ZIP. Saves .ST and .MSA.
- Drag files in and out of the Finder, or use Copy and Paste.
- Drop a picture (JPG, PNG and others) on the window to turn it into an ST
  picture: choose the screen mode, format, colors and crop, with a preview.
  Tick "Do this every time" to skip the question. Right-click the list, Make
  pictures ST format when adding, brings it back.
- Nothing is written until you Save. The first save keeps a .bak copy.
- Right-click files for crunching, extracting, disassembling and more.
- Help, Tips and Keys lists the shortcuts.

BOOT MENU MAKER (Disk menu, Shift+Cmd+M)
  Makes a menu that comes up when the ST starts and runs the games on the disk.
  The live preview shows every change. Open it again later to change the menu,
  also one that was made on the ST itself.
  - Games: up to 30, in your own order, or listed by the menu itself. Drag a
    line to move it. Each can have a long name of up to 35 letters.
  - Letters: 4 kinds with styles, effects and sizes, also smooth with shades.
  - 12 themes, or your own colors: click a part of the preview to change it.
  - Backgrounds: bands, stars, a frame, or any picture, changed to 8 colors.
  - Scrolling text of up to 1000 letters, in 3 sizes.
  - Spacing: how far apart the texts and the games are.
  - Save menu as: keeps the look and texts in a .mnu file. Load menu uses it on
    another disk, with the games of that disk. The ST version reads it too.
  - Rename or move a game on the disk, and the menu follows.
  The plain ST letters come from the ST itself, so they look a little different
  there than in the preview.

MORE TOOLS
  Check for viruses (Disk menu): looks at the boot sector, and cleans it if you
  want. It also looks when you open a disk, and tells you if it finds one.
  Read many floppies in a row (Floppy menu): saves one disk after the other with
  a number in the name, and lists them in DISKLOG.TXT.
  Pack data as Pack-Ice, and Make a ZIP: right-click the files.

REAL FLOPPIES (Floppy button)
  Needs a Greaseweazle on USB with a 3.5 inch drive on it. A PC drive will do.
  The Greaseweazle needs firmware 0.31 or newer; "gw update" updates it.

  Drive setup: choose the drive, and press Test with a disk in it. The port is
  found by itself. If it is not, choose it from the list.
  Read a floppy (Cmd+R): reads the whole disk and opens it. Nothing on the
  floppy changes. If some sectors stay bad you are told which files they damage.
  Save keeps the disk as an ST or MSA image.
  Write changes back to the floppy (Shift+Cmd+R): writes only the tracks that differ,
  after making sure the same disk is still in the drive.
  Write this disk to a floppy: everything on that floppy is replaced. It does
  not need to be formatted.
  Report on the last read or write: what happened on each track.

- Every track is read back and checked after it is written. You are told if one
  is hard to read back, because a real ST may then give a read error.
- 8 to 11 sectors a track need a DD floppy (one hole). 18 or more need an HD one.
- Copy-protected tracks cannot be read.
- Close other programs that use the Greaseweazle first.

OPTIONAL
- Test uses Hatari. It is found by itself in Applications, or set it in Settings.
- Crunching with UPX needs the upx program, from Homebrew: brew install upx
  Unpacking, and the built-in packer, need nothing.

LIMITS
- Copy protection in an .STX cannot be kept in a .ST or .MSA.
- Old ZIP methods (shrink, reduce, implode) are not supported.
- Atomik, Automation 5, Speedpacker and Firepack files are named, not unpacked.

Virus names and texts: the Ultimate Virus Killer book by Richard Karsmakers.
Letters in the boot menu: DejaVu Serif, Comic Relief and Poppins, and Unscii by
Viznut in the preview. These are free fonts; their
licences are inside the app.
