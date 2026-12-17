#!/bin/sh
# Copy the built web interface in, swapping the web fonts for the bundled ones
set -e
sed 's|<link href="https://fonts.googleapis[^>]*>|<link rel="stylesheet" href="fonts.css">|' "$1/index.html" > ui/index.html
cp "$1/dict.csv" ui/dict.csv
