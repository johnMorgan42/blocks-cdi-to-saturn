#!/bin/sh
# Usage: build.sh disc.bin   Makes $B/tetris-saturn.bin and .cue
set -e
cd "$(dirname "$0")"; B=${OUT:-build}; mkdir -p $B/cd
[ -f build/assets.bin ] || python3 -I tools/assets.py "$1" build
CF="-m2 -O2 -std=gnu11 -ffreestanding -fno-builtin -Wall -Wextra -Ibuild -Isrc $EXTRA"
for f in main hw rules modern stream scores; do sh-elf-gcc $CF -c src/$f.c -o $B/$f.o & done; wait
sh-elf-gcc -m2 -Ibuild -Wa,-Ibuild -c src/crt0.s -o $B/crt0.o
sh-elf-gcc -m2 -nostdlib -T src/saturn.ld -Wl,-Map,$B/game.map -o $B/game.elf $B/crt0.o $B/main.o $B/hw.o $B/rules.o $B/modern.o $B/stream.o $B/scores.o -lgcc
sh-elf-objcopy -O binary $B/game.elf $B/cd/0TETRIS.BIN
[ -x $B/sectors ] || gcc -O2 -o $B/sectors tools/sectors.c
SIZE=$(stat -c %s $B/cd/0TETRIS.BIN)
BOOT=; [ -f src/ipblobs/sys_sec.bin ] && BOOT="--defsym WITH_BOOT=1"   # Sega's code, not included: without it only the converter's output starts on a console
sh-elf-as --isa=sh2 -Isrc $BOOT --defsym READ_SIZE=$SIZE -o $B/ip.o src/ip.s
sh-elf-objcopy -O binary $B/ip.o $B/IP.BIN
python3 -I tools/mkdisc.py $B/IP.BIN $B/cd $B/tetris-saturn
sh-elf-size $B/game.elf
