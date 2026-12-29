#!/bin/bash
# set -xe

accent=$(awk -F'"' '/^accent/ {print $2}' ~/.local/state/omarchy/current/theme/colors.toml | cut -c"2-")
background=$(awk -F'"' '/^background/ {print $2}' ~/.local/state/omarchy/current/theme/colors.toml | cut -c"2-")

./nathair --background $background --accent $accent --mode amplitude