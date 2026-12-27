#!/bin/bash
# set -xe

CC="cc"
CFLAGS="-Wall -Wextra -Wpedantic -std=c11 -ggdb -lraylib -lm"
LDFLAGS="-L/usr/local/lib"

$CC $CFLAGS *.c -o nathair $LDFLAGS