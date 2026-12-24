#!/bin/bash
# set -xe

CC="cc"
CFLAGS="-Wall -Wextra -Wpedantic -std=c11 -ggdb"
LDFLAGS=""

$CC $CFLAGS *.c -o nathair $LDFLAGS