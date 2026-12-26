# CD-i to Saturn converter

Turn your own copy of the Philips CD-i version of Tetris into a disc image for the Sega Saturn.

**[Open the converter](https://johnmorgan42.github.io/blocks-cdi-to-saturn/cdi-to-saturn.html)**

This is an unofficial fan project, made with AI help. It is not connected with or endorsed by the owners of Tetris, Philips or Sega.

## What you need
- A raw disc image (`.bin`, about 600 MB) of your own CD-i disc, the "USA, Europe" edition.
- A disc image (`.bin` or `.iso`, track 1) of any Saturn game you own. Every Saturn disc carries a small piece of Sega's code that the console checks for. It isn't included here, so the converter copies it from yours.
- A current version of Edge, Chrome or Firefox, and about 550 MB of free space.

## How to use it
1. [Open the converter](https://johnmorgan42.github.io/blocks-cdi-to-saturn/cdi-to-saturn.html) in your browser. To use it offline, open `cdi-to-saturn.html` above, press **Download raw file**, and open the downloaded file instead.
2. Choose the two disc images and press **Convert**.
3. Save the zip, unzip it, and keep the `.bin` and `.cue` together.
4. Open the `.cue` in a Saturn emulator, or copy both files to a MiSTer.

Everything happens on your computer. Nothing is uploaded.

Please don't share the disc image it makes. It contains the original's pictures, video and music. Whether you may copy a disc you own depends on where you live.

## What you get
All ten scenes with their video and music, the intro, and three ways to play: Classic (the original's rules), Modern (hold, next pieces, T-spins, levels by lines) and Marathon (one scene, endless levels). High scores are saved. One disc works on NTSC and PAL consoles.

| | Classic | Modern and Marathon |
|---|---|---|
| Rotate | A or C | B or C, and A for the other way |
| Drop | B | Up drops instantly, Down drops faster |
| Hold | None | L, R, X, Y or Z |

On the menu, L and R change the mode and Y shows the high scores. Start pauses. A+B+C+Start returns to the menu.

## Box art
There are [fan-made Japanese and US covers](box-art) to print for your own case.

## What is and isn't in here
The converter and source code contain no pictures, video, music or program code from the original, and no Sega code. The one exception in this project is the [box art](box-art), whose back covers have small screenshots showing the original's scenes and artwork. The program was written for this project. Its classic rules, and the routines that read the disc, were worked out by studying the original program, so this is not a clean-room rewrite.

## Tested on
Earlier builds were played on a MiSTer and in the Ymir emulator. The converter was tested in Chrome, and its output in Yabause and Ymir's emulation code without a console BIOS. It has not been tested on a real Saturn.

## Building it yourself
Needs `gcc-sh-elf`, `gcc`, `xorriso`, Node, and Python 3 with Pillow.

    tools/assets.py disc.bin build        # run with python3; cuts out the pictures
    tools/scenes.sh disc.bin build-x/cd   # repacks video and music
    OUT=build-x ./build.sh disc.bin       # compiles the program
    converter/build.sh "$PWD/build-x" /full/path/disc.bin /full/path/saturn-game.bin

`converter/disc.js` reads the CD-i disc and doesn't depend on the Saturn. `converter/saturn.js` makes the Saturn disc. Another system would add its own file beside it.
