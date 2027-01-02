# ST Disk Manager

Manage your Atari ST disk images on your modern computer, or on the ST itself.  View, edit and copy files on Atari ST `.ST` and `.MSA` disk images,
on Windows, Mac and Atari ST.

ST Disk Manager by TjLaZer 2026 - version 1.5.2 for Windows and Mac, version 1.3 for the Atari ST

![ST Disk Manager showing a Degas picture on an ST disk](docs/screenshot.png)

## Download

Ready-to-use packages are in [`release/`](release/):

| File | For |
|------|-----|
| [`STDiskManager_v1.5.2_Windows_TjLaZer_2026.zip`](release/STDiskManager_v1.5.2_Windows_TjLaZer_2026.zip) | Windows 7 or newer. One EXE, nothing to install. |
| [`STDiskManager_v1.5.2_Mac_TjLaZer_2026.zip`](release/STDiskManager_v1.5.2_Mac_TjLaZer_2026.zip) | Intel Macs with macOS 10.13 or newer, Apple Silicon Macs with macOS 11 or newer. |
| [`STDiskManager_v1.3_AtariST_TjLaZer_2026.zip`](release/STDiskManager_v1.3_AtariST_TjLaZer_2026.zip) | Atari ST, STE, TT and Falcon with 1 MB or more. The program, and a floppy image with it. |

The Mac app is not signed with a paid Apple certificate, so macOS stops it the
first time. Right-click it and choose Open, or on macOS 15 and newer open it once
and then press Open Anyway in System Settings, Privacy & Security.

## What it does

- **Disk images:** opens `.ST`, `.MSA`, `.DIM` and `.STX`, also inside a ZIP, and
  saves `.ST` and `.MSA`. Makes new disks from 360 KB to 1.44 MB and converts
  between ST and MSA in batches.
- **Files:** drag and drop both ways, copy and paste, folders, rename, attributes,
  undelete, and text, hex and sector editors with undo.
- **Preview:** Degas, NEOchrome, Spectrum 512, Tiny, CrackArt, GEM IMG and IFF
  pictures, sound samples, text, hex, and a 68000 disassembler that names TOS calls.
- **Crunching:** a built-in packer makes smaller, self-unpacking programs, one at a
  time or as you add them. UPX works too, if you have it. Data files can be packed as Pack-Ice,
  and files can be put in a ZIP.
- **Unpacking:** UPX, ZIP, LZH, Pack-Ice, JAM, Rob Northen, PowerPacker and others.
- **Real floppies:** reads and writes Atari ST disks with a Greaseweazle USB adapter, checks every
  track it writes, and can write back only what changed. Reads many floppies in a row, for archiving.
- **Pictures:** drop a JPG, PNG or other picture on the window to convert it to ST format,
  with a preview, cropping, and ST or STE colors.
- **Boot menus:** puts a menu on the disk that starts your games, see below.
- **Boot sector:** shows the boot code, checks it for viruses, and can install a boot message.
- **Test:** starts the disk in Hatari, or in STEEM on Windows.

Nothing is written until you press Save, and the first save keeps a `.bak` copy.

## Boot menu maker

![The boot menu maker, with the themes and the live preview](docs/bootmenu.png)

Makes a disk of games start with a menu, with a live preview of how it looks on the ST.

- Long names for the games, in your own order.
- 12 themes, or your own colors. Color bands, stars, a frame or your own picture behind it.
- Four kinds of letters in four sizes, with smooth edges if you like, and a scrolling text.
- Adjustable space between the texts.
- Save the look as a `.mnu` file and use it on other disks. All versions read the same files.

## Atari ST version

![ST Disk Manager on an Atari ST](docs/atari-st.png)

Runs on the ST itself, in low, medium and high resolution. It opens and saves images, reads, writes
and formats floppies in the ST's own drive, shows pictures, edits text, crunches and unpacks, and has the same
boot menu maker. It is written for 1 MB or more. See its [README](atari-st/README.TXT) for the keys.

## Limits

- Copy protection in an `.STX` cannot be kept in a `.ST` or `.MSA`.
- Old ZIP methods (shrink, reduce, implode) are not supported.
- Atomik, Automation 5, Speedpacker and Firepack files are recognized, not unpacked.
- The boot message, the start-at-boot options and the built-in packer have been
  checked by disassembly or on an emulated 68000, not on every TOS or real machine.
- The boot menus and the Atari ST version have been tested on emulators, not on every TOS or real machine.
- The virus check looks at the boot sector only, and can miss a virus that hides its code.
  Reports are welcome.

## Building

**Windows:** with MinGW-w64, on Linux or MSYS2:

```
make
```

**Mac:** with Xcode's command line tools:

```
cd mac
./build.sh native
```

Without a Mac, `./build.sh` cross-builds the app on Linux. It needs
`pip install ziglang`, `llvm-lipo` and `rcodesign`. The released app was made this
way; the `native` route has not been tried yet.

**Atari ST:** with Python 3 and an `m68k-elf` GCC and binutils on the path:

```
cd atari-st
bash mk.sh
```

This makes `STDISKM.PRG`, not crunched. After a change in `menu/`, run `bash menu/mk.sh` and `bash menu/emb.sh` first. The
Windows and Mac versions use copies of the same menu: `menu.c`, `cfg.h` and `font.h` in `src/st/`, and `src/menu.h` as
`src/st/menuprg.h`.

| Folder | Contents |
|--------|----------|
| `src/` | Disk, picture, crunching and disassembly code, and the Windows interface |
| `src/st/` | The boot menu and other code shared with the Atari ST version |
| `mac/` | The native Mac interface |
| `atari-st/` | The Atari ST version |
| `tests/` | Tests for the disk code and the packer |
| `third_party/` | Libraries used |

## Credits

Uses [ancient](https://github.com/temisu/ancient) by Teemu Suutari,
[lhasa](https://github.com/fragglet/lhasa) by Simon Howard and
[miniz](https://github.com/richgel999/miniz) by Rich Geldreich. Their licences are in
[`licences/`](licences/).

The Greaseweazle support follows Keir Fraser's public domain [host tools](https://github.com/keirf/greaseweazle).

Boot menu themes follow the menu of AtrUtil, by Ken Siders and TjLaZer. Virus names come from the Ultimate
Virus Killer book by Richard Karsmakers. The menu letters are made from DejaVu Serif, Comic Relief and Poppins, and the
preview uses Unscii by Viznut; see [`licences/fonts.txt`](licences/fonts.txt).
