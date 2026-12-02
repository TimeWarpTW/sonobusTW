# SonobusTW

SonobusTW is a modified version of [SonoBus](https://github.com/sonosaurus/sonobus) 1.7.2 for
playing music together over the internet. It adds, among other things:

- **Send Delay** - an extra delay on the audio you send to one particular person
- **Jamulus Mode**, **Follow the Leader** and **Hear in sync** - ways to line everyone's timing up
- **Charts** - call a song for everyone (looked up on Ultimate Guitar, Sonobus Lounge Songs,
  305Keepers, NJAMP or the Real Book); its chart pops up for everyone in the room
- **Open Sessions**, country flags and instruments, room limits, themes, and more

It connects with regular SonoBus users as normal. See `READ ME FIRST.txt` for everything it does.

## Download

Ready-to-use Mac installers (`SonobusTW-1.7.2-TW<number>.dmg`) are on the **Releases** page of
this repository. Open the .dmg, drag SonobusTW to Applications, and follow `READ ME FIRST.txt`
(the first time, macOS asks you to allow it in System Settings > Privacy & Security).

## Building it yourself (Mac)

You need Xcode (or its Command Line Tools) and CMake. From the top folder of this repository:

```bash
sonobustw/rebuild.sh open
```

builds SonobusTW for this Mac and opens it, and

```bash
sonobustw/package.sh
```

builds it for both Apple Silicon and Intel Macs and makes the installer in `dist/`.
The version number (TW<number>) is the number of changes since SonoBus 1.7.2, so it goes up by
itself with every change.

## License

Same as SonoBus: GPLv3 (or later) with the App Store exception - see `LICENSE` and
`LICENSE_EXCEPTION` in the top folder.
