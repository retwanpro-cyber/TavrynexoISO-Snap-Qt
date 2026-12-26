#!/bin/sh
# Creates ../tavrynexo-iso_<version>.orig.tar.gz: the upstream source WITHOUT the debian/ directory.
# Run it from the project root, on a clean tree (no build/ directory, no *.pyc files).
set -e
cd "$(dirname "$0")/.."
name=$(dpkg-parsechangelog -S Source)
version=$(dpkg-parsechangelog -S Version | sed -e 's/^[0-9]*://' -e 's/-[^-]*$//')
epoch=$(dpkg-parsechangelog -S Timestamp)
out="../${name}_${version}.orig.tar.gz"
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime="@${epoch}" \
    --exclude='./debian' --exclude='./.git' --exclude='./build' --exclude='./obj-*' \
    --exclude='__pycache__' --exclude='*.pyc' --exclude='*.snap' \
    --transform "s,^\.,${name}-${version}," \
    -cf - . | gzip -9n > "$out"
echo "created $out"
