# Tavrynexo ISO for Linux (Snap)

A native Linux (Qt 6 / C++20) tool to create, edit and extract ISO images, with BIOS + UEFI bootable image support.
Interface languages: English, العربية (right-to-left), Français, Español, 简体中文.
Published on the Snap Store as **`tavrynexo-iso`**.

## Features
- Create, open, edit and save **ISO 9660 + Joliet** images (long Unicode names, files > 4 GB)
- Folder tree + file list, drag & drop, add files/folders, rename, delete, new folder
- Extract selected items or the whole image (progress + cancel)
- **El Torito** boot images (BIOS and UEFI) with boot-info-table patching (isolinux / GRUB)
- Capacity bar for CD / DVD / DVD-DL / Blu-ray / Blu-ray-DL, MD5 / SHA-1 / SHA-256 checksums
- Reads Rock Ridge names; saves safely through a temporary file

Mounting and burning are Windows-only features and are not part of the Linux version.

## Build with GitHub Actions
Push this repository to GitHub. The workflow **Build Tavrynexo ISO (Snap)** runs two jobs:
1. **check** - compiles the app with Qt 6, runs the engine round-trip tests, starts the app headless
2. **snap** - builds `tavrynexo-iso_1.0.0_amd64.snap` (core24, strict confinement, `kde-neon-6` extension) and uploads it as the artifact **TavrynexoISO-snap**

Test the snap on Ubuntu:
```
sudo snap install --dangerous ./tavrynexo-iso_1.0.0_amd64.snap
tavrynexo-iso
sudo snap connect tavrynexo-iso:removable-media   # optional: files on external drives
```

## Publish to the Snap Store
**From GitHub Actions**
1. On a computer with snapcraft (`sudo snap install snapcraft --classic`) export store credentials:
   ```
   snapcraft export-login --snaps tavrynexo-iso --channels stable,candidate,beta,edge \
       --acls package_access,package_push,package_release credentials.txt
   ```
2. In the GitHub repository: *Settings -> Secrets and variables -> Actions -> New repository secret*, name it
   `SNAPCRAFT_STORE_CREDENTIALS`, paste the whole content of `credentials.txt`, then delete the file.
3. Publish by pushing a version tag (`git tag v1.0.0 && git push --tags`) or run the workflow manually with *publish* ticked.

**By hand**: `snapcraft upload --release=stable tavrynexo-iso_1.0.0_amd64.snap`

After the store's automated review passes the snap is available with `sudo snap install tavrynexo-iso`.
Add screenshots and a banner on the snap's page at snapcraft.io (Listing tab). To release an update, raise `version` in `snap/snapcraft.yaml` and push a new tag.

## Debian / Linux Mint package (source package for mentors.debian.net)
The `debian/` directory builds a native `.deb` (Qt 6, no network access during the build, `DESTDIR` supported).
Packaging requires: `sudo apt install devscripts debhelper lintian dput cmake qt6-base-dev`

```
# 1. upstream tarball WITHOUT debian/  ->  ../tavrynexo-iso_1.0.0.orig.tar.gz
./tools/make-orig.sh

# 2. test build of the binary package (installable on Linux Mint / Debian)
debuild -us -uc -b
sudo apt install ../tavrynexo-iso_1.0.0-1_amd64.deb

# 3. signed source upload files
debuild -S -sa

# 4. checks, then upload
lintian -EviIL +pedantic ../tavrynexo-iso_1.0.0-1_source.changes
dput mentors ../tavrynexo-iso_1.0.0-1_source.changes
```
Optional CI: the workflow `Build Debian package (lintian check)` (`.github/workflows/debian.yml`) builds the package in Debian unstable,
runs lintian and uploads the `.deb` + the lintian report as the artifact **TavrynexoISO-debian**.

Before the first upload: file an ITP bug (`reportbug wnpp`), then add `(Closes: #NNNNNN)` to the changelog line
`* Initial release.` (lintian reports the warning `initial-upload-closes-no-bugs` until you do).

## Build locally
```
sudo apt install cmake ninja-build g++ qt6-base-dev
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build
./build/tavrynexo-iso
```

## Layout
```
snap/              snapcraft.yaml + desktop entry and icon
src/iso_core.*     portable ISO engine (no Qt)
src/mainwindow.*   Qt user interface
man/               manual page
debian/            Debian source package files
src/strings.inc    UI texts (5 languages)
data/              desktop file, metadata, icons installed by CMake
tests/             engine tests
tools/             icon generators (Pillow)
```

License: MIT (see `LICENSE`).
