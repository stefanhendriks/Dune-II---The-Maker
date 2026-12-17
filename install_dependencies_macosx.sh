#!/bin/bash

set -euo pipefail

# Install for Mac OS
# Requires homebrew

echo  ---------------------------------
echo  ---                           ---
echo  ---  Installing dependencies  ---
echo  ---                           ---
echo  ---------------------------------

brew install --quiet cmake ninja pkg-config sdl3 sdl3_ttf sdl3_image sdl3_mixer sdl3_net catch2 dylibbundler