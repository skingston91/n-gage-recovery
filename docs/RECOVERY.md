# Recovery notes

These notes record what worked on one original Nokia N-Gage (NEM-4) in December 2026. The phone reached the Nokia logo or the time screen, then powered off, or later showed `Device startup failed`. `C:` still had free space. Personal dumps from that phone are not in this repository.

Use one recognizer at a time. After every phone boot, copy the new logs and recovered folders onto the computer before the next boot.

## Credits

Michael Fitzmayer ([mupfdev](https://github.com/mupfdev), [ngagesdk](https://github.com/ngagesdk)) wrote the N-Gage emulator and the recovery tools that sit beside it. This recovery used his `ngreset` card to wipe `C:`, and it relied on the emulator, `ngflash`, and [FLASHING.md](https://github.com/ngagesdk/ngage-emu/blob/main/docs/FLASHING.md) to understand how the original N-Gage starts, formats `C:`, and can be recovered. The recognizers here were built with his [N-Gage toolchain](https://github.com/ngagesdk/ngage-toolchain).

- [ngage-emu](https://github.com/ngagesdk/ngage-emu)
- [ngreset](https://github.com/ngagesdk/ngage-emu/tree/main/device/ngreset)
- [ngflash](https://github.com/ngagesdk/ngage-emu/tree/main/tools/ngflash)

## Symptoms and first checks

- A white screen with a full `C:` is a different fault. This kit is for a phone that starts and then dies, or that reports a startup failure, while `C:` still opens.
- If the phone stops on the Nokia logo with the card inserted, take the card out and boot several times with no card. That restored a phone that died while a heavy recognizer was on the card.
- `Device startup failed. Contact the retailer` can appear after a recovery boot and still be followed by a usable start. Keep the logs. Do not treat that screen alone as a dead phone.
- Boot the phone with no card before trusting a wipe or a restore. The recovered phone started cleanly with no card after `C:` was formatted.

## Backup order

1. `ngprobe.mdl` — confirm the card tool runs, and record free space.
2. `nglist.mdl` — write `E:\probe\clist.txt`.
3. `nglog.mdl` — copy the starter log.
4. `nguser.mdl` — contacts, calendar, notes, bookmarks, pinboard, mail, and photos, 20 files per boot.
5. `ngrest.mdl` — game saves and the remaining user files, 20 files per boot.

Keep going until the log says done, or until a cutoff is chosen. Copy each finished batch off the card. The computer copies under `from-phone/` are the backup. The card is only the transfer medium.

`ngback.mdl` walks all of `C:` and has crashed a phone that the 20-file copies survived. Use it only after the smaller copies have worked.

## Files that hang or fail

A directory listing can succeed for a file whose contents return `KErrCorrupt` (`-20`). Record the path, skip that file, and continue.

On this phone these paths were unsafe to keep reading:

- `C:\system\Data\backgroundimage.mbm` — the phone powered off while the file was read. `ngrest.mdl` skips it.
- `C:\system\Apps\6r55\` — the save folder hung the copy.
- `C:\system\midp\Gameloft SA\untrusted\NYNights\` and `SC-CT\` — listing returned `-20`. `ngfix.mdl` can delete a named corrupt folder after the listing has identified it.

A directory list failure is often temporary. Do not write the folder itself into `failed.txt`. Only a file that failed on its own stay skipped. The rest tool in this repository follows that rule.

Java `.jar` files are game programs. They are optional for a personal-data recovery, and a later restore must not put the matching `.jad` records back without those programs.

## When to stop copying

Stop when contacts, calendar, notes, mail, photos, and the game saves you care about are on the computer. Unreadable game folders can be left behind. A reasonable cutoff is better than more boots that hang on the same paths.

Before any wipe, check that the computer backup contains the personal files and that a second copy matches the first.

## Wipe C: with ngreset

`ngreset` is Michael Fitzmayer's card kit from [ngage-emu](https://github.com/ngagesdk/ngage-emu/tree/main/device/ngreset). It is not stored in this repository. The kit places:

```text
E:\System\Programs\SharedDataServer.exe
E:\ngreset\armed.txt
```

The card program runs in place of the ROM `SharedDataServer.exe`, erases `C:`, and asks the phone to format `C:` on the next start. It does not reflash the firmware. It deletes contacts, messages, settings, and installed programs on `C:`. The MMC, the IMEI, and the permanent phone settings stay.

On this phone the wipe worked. `E:\ngreset\log.txt` said:

```text
started, C: opens, wiping it
erased 1 (0), disarmed (0), restarting
```

After the wipe, delete `E:\System\Programs\SharedDataServer.exe` from the card. Leave the recovery recognizers off until the phone boots with no card and asks for the time.

The Mac cannot write the phone `C:` drive directly. Restored files have to be copied by a recognizer running on the phone.

## Restore after the wipe

Put the recovered folders back on the card:

- `E:\userdata\` — contacts, calendar, notes, bookmarks, pinboard, mail, photos
- `E:\rest\system\Apps\` — game saves
- `E:\rest\system\Schedules\`
- `E:\backup\C\system\Data\T9UDB0f.DAT` and `SavedDecks.db`

Then install `ngput.mdl` only. After the phone is stable, 100 files per boot is enough. Read `E:\put\copy.txt`.

The restore tool in this repository:

- copies personal files and game saves
- skips `.jar` files, log files, and the incomplete Might and Magic `rms.db`
- leaves Java `.jad` records, favourites, and `Appinst.ini` on the card
- leaves `CntModel.ini` alone once `C:` already has one

`CntModel.ini` changes size while the phone runs. A size-only check copies it on every boot, and the screen then says `PUT partial` even though the other files are already back.

A same-size destination is skipped. The log line is `same`. If a file is on the card and never appears in `copy.txt`, copy that path explicitly on a later tool. On this phone the mail stores `00001000`, `00100001`, `00100002` and `Nokia\Images\Pictures\1.ota` through `4.ota` were absent from the first restore log. A later explicit check found those destinations already present at the backup sizes.

## Applications system error after restore

The first restore copied `C:\system\midp` install records without the `.jar` programs. Opening Applications then showed System error. The same restore also put back:

- `C:\system\Apps\AppInst\Appinst.ini`, which still named installer packages that were no longer on the phone
- `C:\system\Apps\emame\` and `C:\system\Apps\picodriveS60\`, folders with settings and no programs
- `C:\system\favourites\`, shortcuts to pictures that were not restored

`ngclean.mdl` deletes those paths and leaves contacts, calendar, notes, mail, photos, and game saves in place. Edit the paths in `tools/ngclean/src/ngclean.cpp` before using it on another phone. Disable `ngput.mdl` first, or the restore tool can copy the Java records back.

On this phone the cleanup log said `deleted 25 copied 0 errors 0`, and the Applications error was gone.

After the phone is healthy, move every recovery `.mdl` to `E:\system\disabled\`. Game installs belong on the game MMC cards, not on the recovery card.

## Card hygiene

On macOS, delete AppleDouble files before the card goes back in the phone:

```sh
rm -f /Volumes/NO\ NAME/system/recogs/._*
```

`scripts/install-tool.sh` installs one plugin and moves the others to `system/disabled`.
