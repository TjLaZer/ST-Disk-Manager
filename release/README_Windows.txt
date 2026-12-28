ST DISK MANAGER 1.2 - by TjLaZer 2026

Views, edits and copies files on Atari ST disk images. One program, nothing to
install: run STDiskManager.exe.

OPENS    .ST .MSA .DIM and .STX, also inside a ZIP
SAVES    .ST and .MSA

- Drag files in and out, or use Ctrl+C and Ctrl+V.
- Nothing is written until you press Save. The first save keeps a .bak copy.
- Undo goes back 30 steps.
- Programs can be crunched as you add them, with the built-in packer or UPX.
  Right-click the list to change the choice, or to crunch programs already on
  the disk. Unpack (F6) restores them.
- Press F1 in the program for tips and keys.

LIMITS
- Copy protection in an .STX cannot be kept in a .ST or .MSA.
- Old ZIP methods (shrink, reduce, implode) are not supported.
- Atomik, Automation 5, Speedpacker and Firepack files are named, not unpacked.
- Desk accessories, and programs with extra data stuck on the end, are not
  crunched.
- UPX needs your own upx.exe. Set it in Tools, Settings.

SOURCE
Build with MinGW-w64: make
Uses ancient (Teemu Suutari, BSD-2), lhasa (Simon Howard, ISC) and
miniz (Rich Geldreich, MIT). Their licences are in third_party.
