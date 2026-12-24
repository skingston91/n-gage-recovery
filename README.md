# N-Gage recovery

Boot tools for an original Nokia N-Gage (NEM-4, Series 60 1st Edition) that will not finish starting. The usual white-screen case is a full `C:` drive. This kit is for the other case: the phone reaches the Nokia logo or the time screen, then powers off, and `C:` still has free space.

These programs are Symbian recognizers. AppArc loads every `.mdl` in `?:\system\recogs\` at boot, including one on the MMC card. A recognizer can run even when the phone UI never appears, and it can write results to the card.

Personal phone dumps do not belong in this repository.

## What to put on the card

Format is not required. The card needs:

```text
E:\system\recogs\<one-tool>.mdl
```

Copy only one recognizer into `recogs` at a time. Leave the others out, or keep them in a folder the phone does not scan, such as `E:\system\disabled\`.

On macOS, delete AppleDouble files before the card goes back in the phone:

```sh
rm -f /Volumes/NO\ NAME/system/recogs/._*
```

## Safe order

1. `ngprobe.mdl` — confirm the card recognizer runs, and record free space on `C:`, `D:`, and `E:`.
2. `nglist.mdl` — write a read-only listing of `C:` to `E:\probe\clist.txt`.
3. `nglog.mdl` — copy `C:\Nokia\StarterMonLog.txt` to the card.
4. `nguser.mdl` — copy contacts, calendar, notes, bookmarks, pinboard, mail, and photos to `E:\userdata\`, 20 files per boot.
5. `ngrest.mdl` — copy the remaining saves and other user files to `E:\rest\`, 20 files per boot.

Use `ngback.mdl` only after the smaller copies have worked. A full `C:` walk has crashed a phone that the 20-file copies survived.

`ngfix.mdl` deletes named corrupt folders. Edit the paths in `tools/ngfix/src/ngfix.cpp` to match the listing from that phone. Do not run it against folders you have not identified.

`ngrescue` is source only. It moves files off `C:` when free space is low. Do not use it on a phone that already has free space.

## After each boot

The copy tools stop after 20 new files and show one of:

- `USER more` or `REST more` — budget used, boot again
- `USER partial` or `REST partial` — the pass finished, but a file was recopied or a path failed
- `USER done` or `REST done` — nothing new to copy and no errors

Read `E:\userdata\copy.txt` or `E:\rest\copy.txt` on a computer. Copy the recovered folders off the card before the next phone boot.

## If the phone stops on the Nokia logo

Take the card out and boot the phone several times with no card. That restored a phone that died on the logo while a heavy recognizer was on the card.

Do not keep rebooting with the card inserted.

## Known hazards

- `C:\system\Data\backgroundimage.mbm` powered the phone off while it was being read. `ngrest.mdl` skips that file.
- A file can still appear in a directory listing after its contents return `KErrCorrupt` (`-20`).
- `C:\system\Data\CntModel.ini` can change size across boots. A size check will copy it again and the user-data tool may never say done.
- A full recursive backup can overflow a small stack or run long enough for the phone to reset. The later copy tools keep a 1 KB buffer on the heap and copy at most 20 files per boot.

## Build

The plugins in `plugins/` are the builds used on the phone. To rebuild, use the N-Gage homebrew toolchain and set `NGAGESDK` to the SDK root:

```sh
cd tools/nguser
cmake --preset ngage-release
cmake --build --preset ngage-release
```

The result is `out/build/ngage-release/nguser.mdl`.

Each tool is a DLL recognizer. It exports `CreateRecognizer`, starts a helper thread, and returns immediately so boot is not blocked.
