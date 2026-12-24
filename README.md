# N-Gage recovery

Boot tools for an original Nokia N-Gage (NEM-4, Series 60 1st Edition) that will not finish starting. The usual white-screen case is a full `C:` drive. This kit is for the other case: the phone reaches the Nokia logo or the time screen, then powers off, and `C:` still has free space.

These programs are Symbian recognizers. AppArc loads every `.mdl` in `?:\system\recogs\` at boot, including one on the MMC card. A recognizer can run even when the phone UI never appears, and it can write results to the card.

Personal phone dumps do not belong in this repository.

The longer record of the December 2026 recovery, including the wipe, the restore, and the Applications error, is in [docs/RECOVERY.md](docs/RECOVERY.md).

## How to use

1. Copy the memory card to the computer before changing it. Keep that copy until the phone is healthy again.
2. Put the card in the computer and install one tool:

```sh
scripts/install-tool.sh "/Volumes/NO NAME" ngprobe
```

3. Eject the card, put it in the phone, and boot. Wait for the tool screen, or for the phone to finish starting if the screen is brief.
4. Put the card back in the computer. Read the tool log, and copy any new recovered folders off the card.
5. Repeat with the next tool in the safe order below. Use one recognizer at a time.
6. When the personal files and saves you want are on the computer, stop. A wipe of `C:` deletes the phone copy, so check the computer backup first.
7. After a wipe, boot once with no card. Then restore with `ngput.mdl`, and run `ngclean.mdl` if Applications shows System error.
8. When the phone is healthy, remove every recovery `.mdl` from `system/recogs` and put the card's own files back.

Game saves live on the phone `C:` drive. The games themselves live on the MMC. Restoring saves does not put the games back on the card.

## Credits

Michael Fitzmayer wrote the N-Gage emulator, the `ngflash` recovery tools, and `ngreset`. His work on the phone hardware, the start-up path, and the `C:` wipe is what made this recovery possible.

- Emulator: [ngagesdk/ngage-emu](https://github.com/ngagesdk/ngage-emu)
- `ngreset`: [device/ngreset](https://github.com/ngagesdk/ngage-emu/tree/main/device/ngreset)
- `ngflash` and flashing notes: [tools/ngflash](https://github.com/ngagesdk/ngage-emu/tree/main/tools/ngflash) and [docs/FLASHING.md](https://github.com/ngagesdk/ngage-emu/blob/main/docs/FLASHING.md)
- Toolchain used to build these recognizers: [ngagesdk/ngage-toolchain](https://github.com/ngagesdk/ngage-toolchain)

## What to put on the card

Format is not required. The card needs:

```text
E:\system\recogs\<one-tool>.mdl
```

Copy only one recognizer into `recogs` at a time. Leave the others out, or keep them in a folder the phone does not scan, such as `E:\system\disabled\`.

```sh
scripts/install-tool.sh "/Volumes/NO NAME" ngprobe
```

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
6. Copy the recovered folders onto the computer and check them.
7. If `C:` still cannot boot reliably, wipe `C:` with Michael Fitzmayer's `ngreset` card, then boot once with no card.
8. `ngput.mdl` — copy the recovered personal files and game saves back to `C:`, 100 files per boot.
9. `ngclean.mdl` — remove restored Java records and other leftovers that make Applications show System error.

Use `ngback.mdl` only after the smaller copies have worked. A full `C:` walk has crashed a phone that the 20-file copies survived.

`ngfix.mdl` deletes named corrupt folders. Edit the paths in `tools/ngfix/src/ngfix.cpp` to match the listing from that phone. Do not run it against folders you have not identified.

`ngclean.mdl` also deletes phone-specific leftovers: `Appinst.ini`, empty emulator folders, and favourites. Edit those paths before using it on another phone. Disable `ngput.mdl` before the cleanup boot.

`ngrescue` is source only. It moves files off `C:` when free space is low. Do not use it on a phone that already has free space.

`ngreset` is Michael Fitzmayer's card kit from [ngage-emu](https://github.com/ngagesdk/ngage-emu/tree/main/device/ngreset). It erases and formats `C:`. It does not reflash the firmware. Back up first. Details are in [docs/RECOVERY.md](docs/RECOVERY.md). His `ngflash` tools are the path for a phone that needs a firmware flash or a box-based `C:` format.

## After each boot

The copy tools stop after their file budget and show one of:

- `USER more`, `REST more`, or `PUT more` — budget used, boot again
- `USER partial`, `REST partial`, or `PUT partial` — the pass finished, but a file was recopied or a path failed
- `USER done`, `REST done`, or `PUT done` — nothing new to copy and no errors

`ngclean.mdl` shows `CLEAN done` when the cleanup pass finishes with no errors.

Read the matching log on a computer. Copy the recovered folders off the card before the next phone boot.

## If the phone stops on the Nokia logo

Take the card out and boot the phone several times with no card. That restored a phone that died on the logo while a heavy recognizer was on the card.

Do not keep rebooting with the card inserted.

## Known hazards

- `C:\system\Data\backgroundimage.mbm` powered the phone off while it was being read. `ngrest.mdl` skips that file.
- A file can still appear in a directory listing after its contents return `KErrCorrupt` (`-20`).
- A directory list failure can be temporary. Skip the file that failed. Do not blacklist the folder.
- `C:\system\Data\CntModel.ini` can change size across boots. `ngput.mdl` leaves an existing `CntModel.ini` in place so the restore can finish.
- Restoring `C:\system\midp` `.jad` records without the matching `.jar` programs makes Applications show System error. `ngput.mdl` leaves those Java records on the card. `ngclean.mdl` removes them if an earlier restore already copied them.
- A full recursive backup can overflow a small stack or run long enough for the phone to reset. The later copy tools keep a 1 KB buffer on the heap and copy a fixed number of files per boot.

## Build

The plugins in `plugins/` are the builds used on the phone, except `ngput.mdl`, which is the safer rebuild described in the recovery notes. To rebuild, use the N-Gage homebrew toolchain and set `NGAGESDK` to the SDK root:

```sh
cd tools/nguser
cmake --preset ngage-release
cmake --build --preset ngage-release
```

The result is `out/build/ngage-release/nguser.mdl`.

Each tool is a DLL recognizer. It exports `CreateRecognizer`, starts a helper thread, and returns immediately so boot is not blocked.
