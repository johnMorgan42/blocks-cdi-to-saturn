#!/bin/sh
# Repack all the video and music for the Saturn. Usage: scenes.sh disc.bin outdir   (about 465 MB)
set -e
cd "$(dirname "$0")"; mkdir -p "$2"
gcc -O2 -o "$2/stream" stream.c
RLV=47472; k=0
for s in 0:19586 19586:20213 39799:20228 60027:23068 83095:19587 102682:20226 122908:20263 143171:20171 163342:20211 183553:20022; do
  "$2/stream" "$1" $((RLV + ${s%:*})) ${s#*:} 0 "$2/SCENE$k.STR"; k=$((k+1))
done
python3 -I music.py "$1" "$2/SCENE10.STR"
"$2/stream" "$1" $((RLV + 203575)) 1608 0 "$2/SCENE11.STR" 82
