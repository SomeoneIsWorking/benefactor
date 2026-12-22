---
id: 63
title: Accept the other forms the same three disks come in
status: done
created: 2026-12-22
---

The setup takes only the three files WHDLoad's installer makes (0062), which few players have. It should also take
the forms preserved disks usually come in. A form is accepted only when unpacking it gives the three known contents,
so the game never runs from anything it was not tested with.

## What is on the disks

From the imager's source in WHDLoad's Benefactor package (`Benefactor.islave.asm`):

- Disk 1, track 0: an ordinary AmigaDOS track, 5,632 bytes, followed by 640 zero bytes in the file.
- Every other track (159 on disk 1, 160 on disks 2 and 3): one block of 6,272 bytes after the usual sync word. A
  long with the track number and the length, the same long inverted, the data, and an inverted sum of the data; each
  long as its odd bits, then its even bits.

160 tracks of 6,272 bytes are the 1,003,520 bytes of each file. One small decoder serves every form that keeps the
raw track.

## The forms

| Form | Can it hold the disks? | What it takes | Licence |
|---|---|---|---|
| `.ipf` | Yes, what preserved originals usually are | An IPF reader for the data blocks only (gaps are not needed), and the track decoder | The preservation society's own library is for non-commercial use and not free software: not used. The format is described in the public-domain Disk-Utilities (`ipfinfo/ipf.txt`), enough for a reader of our own |
| Extended `.adf` (`UAE-1ADF`, `UAE--ADF`) | Yes, when its tracks are raw | Its track table, then the same decoder | Ours |
| `.scp` | Yes | Turning flux timings into bits, then the same decoder. The most work and the rarest | Format is published |
| WHDLoad folder as `.zip` | Yes | Works since 0062: the disks are found among the other files | - |
| WHDLoad folder as `.lha` | Yes | An LHA reader (`-lh0-`, `-lh5-`) | Ours, or a permissively licensed one after reading its terms |
| Ordinary `.adf` | No: 901,120 bytes for 1,003,520 bytes of disk. Those in circulation are cracked versions, which are different programs (0035) | - | - |
| `.dms` | Not normally: it packs what an ordinary `.adf` holds | - | - |

## Order

1. The track decoder and `.ipf`, alone, three at once, or in a ZIP.
2. Extended `.adf`, with the decoder in place.
3. `.lha`.
4. `.scp` only if someone asks.

## How it is shown

No real `.ipf` of the game is at hand. A test tool writes the three known files back into raw tracks and wraps them as
each form; the setup must give the known sums again. That shows our reading of the format, not a real preserved file,
so the first release says it is new and the refusal names the track that could not be read.

The setup screen and the README then list what works.

## Done

2026-12-22: `.ipf`, extended `.adf` and `.lha` are read (`src/platform/disk_forms.h`, `raw_disk.h`, `lha_archive.h`), on
the setup screen, and the first two also inside a ZIP. An extended ADF or IPF inside an LHA is not looked for. The player's
three disks written out as each form and chosen on the setup screen start the game; a damaged one is refused by track.
Disks named on the command line, which RecompLauncher checks by sum, must still be the plain images. No real `.ipf`
of the game has been tried. `.scp` is left until someone asks.
