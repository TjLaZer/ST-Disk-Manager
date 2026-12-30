# ST Disk Manager

Manage your Atari ST disk images on your modern computer.  View, edit and copy files on Atari ST `.ST` and `.MSA` disk images, on Windows
and Mac.

ST Disk Manager by TjLaZer 2026 - version 1.4.1

![ST Disk Manager showing a Degas picture on an ST disk](docs/screenshot.png)

## Download

Ready-to-use packages are in [`release/`](release/):

| File | For |
|------|-----|
| [`STDiskManager_v1.4.1_Windows_TjLaZer_2026.zip`](release/STDiskManager_v1.4.1_Windows_TjLaZer_2026.zip) | Windows 7 or newer. One EXE, nothing to install. |
| [`STDiskManager_v1.4.1_Mac_TjLaZer_2026.zip`](release/STDiskManager_v1.4.1_Mac_TjLaZer_2026.zip) | Intel Macs with macOS 10.13 or newer, Apple Silicon Macs with macOS 11 or newer. |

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
  time or as you add them. UPX works too, if you have it.
- **Unpacking:** ZIP, LZH, Pack-Ice, JAM, Rob Northen, PowerPacker and others.
- **Real floppies:** reads and writes Atari ST disks with a Greaseweazle USB adapter, checks every
  track it writes, and can write back only what changed.
- **Pictures:** drop a JPG, PNG or other picture on the window to convert it to ST format,
  with a preview, cropping, and ST or STE colours.
- **Boot sector:** shows the boot code, and can install a boot message.
- **Test:** starts the disk in Hatari, or in STEEM on Windows.

Nothing is written until you press Save, and the first save keeps a `.bak` copy.

## Limits

- Copy protection in an `.STX` cannot be kept in a `.ST` or `.MSA`.
- Old ZIP methods (shrink, reduce, implode) are not supported.
- Atomik, Automation 5, Speedpacker and Firepack files are recognised, not unpacked.
- The boot message, the start-at-boot options and the built-in packer have been
  checked by disassembly or on an emulated 68000, not on every TOS or real machine.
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

| Folder | Contents |
|--------|----------|
| `src/` | Disk, picture, crunching and disassembly code, and the Windows interface |
| `mac/` | The native Mac interface |
| `tests/` | Tests for the disk code and the packer |
| `third_party/` | Libraries used |

## Credits

Uses [ancient](https://github.com/temisu/ancient) by Teemu Suutari,
[lhasa](https://github.com/fragglet/lhasa) by Simon Howard and
[miniz](https://github.com/richgel999/miniz) by Rich Geldreich. Their licences are in
[`licences/`](licences/).

The Greaseweazle support follows Keir Fraser's public domain [host tools](https://github.com/keirf/greaseweazle).
