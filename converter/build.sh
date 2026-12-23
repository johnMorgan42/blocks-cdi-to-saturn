#!/bin/sh
# Make the finished page. Usage: converter/build.sh build-dir cdi.bin disc-with-boot-code.bin
# The disc images are only used to work out the checksum of a correct result.
set -e
cd "$(dirname "$0")"; python3 -I makekit.py "$1" kit.json; node finish.js "$2" "$3"
