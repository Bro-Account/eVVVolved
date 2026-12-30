# VVV (Virtual Volumes View) 2.0 — eVVVolved

[![Windows build](https://github.com/Bro-Account/eVVVolved/actions/workflows/windows.yml/badge.svg)](https://github.com/Bro-Account/eVVVolved/actions/workflows/windows.yml)
[![Linux build](https://github.com/Bro-Account/eVVVolved/actions/workflows/linux.yml/badge.svg)](https://github.com/Bro-Account/eVVVolved/actions/workflows/linux.yml)

| Light | Dark (Development) |
|:---:|:---:|
| ![VVV 2.0 browsing a catalog](docs/screenshot.png) | ![VVV 2.0 in dark mode](docs/screenshot2.png) |

VVV catalogs the content of removable volumes (external drives, CDs, DVDs) so you can
browse and search them offline. Folders and files can also be arranged in a virtual
file system that holds files from many volumes.

This is an independent continuation of [VVV](https://vvvapp.sourceforge.net) by
Fulvio Senore and the VVV team. It started from the Apple Silicon fork by
Sven Varkel and is now developed for Windows, Linux and macOS. The version 2.0
signals that catalogs created by pre-2.0 versions must be converted once (see
below).

## What changed from VVV 1.5

**All platforms:**

- Modernized toolchain: wxWidgets 3.2 (3.3 on macOS), TagLib 2.3.2, and the embedded
  database engine moved from Firebird 2.1 to **Firebird 5**.
- Old catalogs use the Firebird 2 on-disk format and are detected early, and
  the app can convert them itself (see below); command-line mode reports the
  needed conversion to `stderr` and no longer hangs.
- Fresh icon set: the toolbar and tree/list icons are Microsoft
  [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons)
  in consistent outline style (blue-accent catalog disc).
- Folder icon color is configurable: trees and file lists show folders in a
  two-tone File-Explorer-like style, colored via Tools → Options → General
  (default amber `#FFD35C`, restorable with the *Default* button) and stored
  in the settings.
- Catalogs record the total and free space of each volume as a snapshot taken
  when the volume is cataloged or updated (shown in the volume's properties
  with that date). The catalog structure version is now 25, so catalogs from
  earlier 2.0 builds (and 1.5 catalogs after their one-time conversion) are
  upgraded automatically on first open; a volume cataloged before this change
  shows no space figures until it is updated.
- Local catalogs are stored **read-only**: opening, browsing or searching a
  catalog no longer writes to the file (byte-identical, same timestamp), so
  file-sync tools and incremental backups do not re-transfer a multi-GB
  catalog after every open. The flag is switched transparently while you edit
  and restored when the catalog is closed — see *Opening a catalog does not
  modify it* below.
- Folder rows in the physical view show their full recursive size in the
  Size column, and all sizes use binary units (KiB, MiB, GiB, TiB) instead of
  the old "MB" label. The calculation can be switched off under
  *View → Show folder sizes* if a folder tree is very large.

**Windows:**

- Native 64-bit build with CMake and Visual Studio (32-bit was dropped with 2.0).
- Per-monitor high-DPI support: the whole UI, toolbar and icons scale with the
  display; window and column layouts are stored DPI-independent.
- Scanning a folder reads it in one pass instead of two (the old code walked
  every directory twice, once for files and once for subfolders), and long
  paths beyond the 260-character Windows limit are supported.

**Linux:**

- arm64 (Raspberry Pi tested) and x64 builds; each ships a self-contained
  Firebird 5 runtime plus the Firebird 2.5 engine that converts old catalogs,
  staged by `scripts/fetch-linux-deps.sh`.

**macOS (inherited from the Apple Silicon fork):**
native arm64 build (wxWidgets 3.3, TagLib 2, Firebird 5 fetched by `scripts/fetch-firebird.sh`),
self-contained `VVV.app`, old-catalog conversion inside the app.

## Converting catalogs from VVV 1.5 and older

Old catalogs use the Firebird 2 on-disk format (ODS 11), and Firebird 5 cannot
open it. They must be converted once. Converted catalogs are stored read-only
(see *Opening a catalog does not modify it* below), so browsing them later
leaves the file untouched.

- **Windows / Linux:** the app converts the catalog in place. Open the old
  catalog, answer Yes, and the app replaces the file with its new-format copy
  while keeping the original unchanged next to it as `<name>-vvv15.vvv` (a
  number is appended if that name is taken), so it stays usable with VVV 1.5.
  The row counts of every table are verified before the switch; plan free
  space for roughly twice the old catalog size. The old engine needed to read the
  ODS 11 format (a trimmed Firebird 2.5: `gbak` and `isql`) is bundled in a
  `firebird-2.5` subfolder next to the program — no installation and no
  network access. Without that subfolder the app explains what is missing.
- **Standalone converter (fallback):** the self-contained `catalog-converter`
  folder remains useful for mass conversions (wildcards, drag several files
  onto `convert-old-catalog.cmd`) and is available from the
  [Releases page](https://github.com/Bro-Account/eVVVolved/releases). It
  bundles every engine it needs and can convert many catalogs in one run —
  one failing catalog does not stop the others.
- **macOS:** the app converts it in place: open the old catalog, answer Yes and
  pick a name for the new one (default `<name>-fb5.vvv`). From a source
  checkout, `scripts/migrate-catalog.sh` does the same on the command line.

## Building on Windows

Requirements: Visual Studio 2022/2026 Build Tools with the C++ CMake tools
component (Visual Studio 18 2026 generator tested), Windows PowerShell 5.1.

Populate a `deps/` folder next to (or one level above) this checkout. The
script `scripts/fetch-windows-deps.ps1` does that for you from the official
downloads (wxWidgets 3.4.0 prebuilt MSVC x64 binaries, the Firebird 5.0.5
zip kit and a static TagLib 2.3.2 build; needs 7-Zip, CMake and the
Build Tools):

```powershell
.\scripts\fetch-windows-deps.ps1
```

or assemble the folders manually:

```text
deps\wxWidgets-3.4.0-x64     official wxWidgets 3.4.0 MSVC prebuilt DLLs (+ headers)
deps\taglib-install-x64      TagLib 2.3.2 static build (lib\tag.lib + include\taglib)
deps\firebird-5.0.5-x64      Firebird 5.0.5 runtime for the embedded engine
```

Then from this repository root:

```powershell
.\build.ps1
```

The script configures, builds and stages a `run-x64/` folder that contains the
application, the wxWidgets DLLs and the Firebird 5 runtime — self-contained,
runnable as-is. `build-x64/` holds the CMake build tree.

Windows builds are 64-bit only since VVV 2.0.

## Installing on Linux

Releases provide a Debian package for arm64 and amd64/x64 (Debian 13,
Ubuntu 24.04 and newer; the build baseline is glibc 2.39):

```bash
sudo apt install ./evvvolved_2.0.0.0_arm64.deb
```

The package installs to `/opt/evvvolved`, adds an **eVVVolved** entry to the
application menu and registers the icons. wxGTK 3.2 is the only non-base
system dependency (pulled in automatically; libc, libstdc++ and zlib are
declared too); the Firebird 5 runtime, the Firebird 2.5
conversion helper and TagLib are inside the package. Remove it again with
`sudo apt remove evvvolved` — catalogs and settings stay in your home folder.

The portable tarball is still available: extract it anywhere and run
`vvv-start.sh` (wxGTK 3.2 must be installed). CI publishes the tarball and the
`.deb` for both architectures with every green Linux build.

## Building on Linux

Tested on Raspberry Pi OS (Debian 13, aarch64); x64 Linux works the same way.
The distribution packages provide the toolchain and wxWidgets; TagLib 2 is
bundled into the install tree, so an older system TagLib is fine. The Firebird
runtimes come from the same self-contained `deps/` pattern as the other
platforms:

```bash
scripts/fetch-linux-deps.sh      # apt packages, TagLib if < 2.0, Firebird 5 runtime
                                 # and the Firebird 2.5 conversion helper
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/build/install"
cmake --build build -j
cmake --install build --component Unspecified
build/install/vvv-start.sh       # sets the Firebird env and launches the app
```

Build the `.deb` from the same source tree (the package installs to
`/opt/evvvolved`, hence the separate prefix):

```bash
cmake -S . -B build-deb -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/evvvolved
cmake --build build-deb -j
cpack --config build-deb/CPackConfig.cmake -G DEB
```

The architecture is detected automatically (`deps/firebird-5.0.5-<arch>` and
`deps/firebird-2.5-<arch>` with `<arch>` = arm64 or x64); pass
`-DVVV_FIREBIRD_ROOT=…` / `-DVVV_FB25_ROOT=…` to override. The CI workflow
`.github/workflows/linux.yml` builds both architectures (native arm64 runner
plus x64) and uploads `vvv-linux-arm64` / `vvv-linux-x64` artifacts with the
tarball and the `.deb`.

### Installer

With the staged `run-x64/` folder in place, build the Windows installer with
Inno Setup 7 (7.1.1 tested):

```powershell
& "$env:LOCALAPPDATA\Programs\Inno Setup 7\ISCC.exe" InnoSetup\vvv.iss
```

It packages the whole staged tree and installs into the native
`C:\Program Files\VVV (Virtual Volumes View)`. Upgrading over a VVV 1.5
installation works: the same setup identity replaces the old program entry,
`.vvv` file associations point at the new location, user settings are kept,
and a default-checked task removes the old 32-bit program folder from
`Program Files (x86)` — its files are program files only (its uninstaller is
deliberately not run, since it would delete the shared user settings).

For an unattended install, capture the wizard choices once and replay them:

```powershell
# save the chosen options during a normal install
.\VVV-2.0.0.0-Setup.exe /SAVEINF="C:\temp\vvv-setup.inf"

# unattended install with those options
.\VVV-2.0.0.0-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART `
    /LOADINF="C:\temp\vvv-setup.inf" /LOG="C:\temp\vvv-install.log"
```

`/SILENT` shows a progress window, `/VERYSILENT` shows none. The installer
targets `Program Files`, so the UAC prompt still appears unless the command
runs elevated. To skip individual tasks without an INF file, pass
`/TASKS="!desktopicon"` (and `!deleteold` to keep an old 1.5 folder). The
uninstaller accepts the same silent switches.

## Building on macOS

Requirements: macOS on Apple Silicon, Xcode command line tools, Homebrew.

```bash
brew install cmake wxwidgets taglib
scripts/fetch-firebird.sh                  # official Firebird 5 arm64 pkg, extracted to deps/, no install
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/build/install"
cmake --build build -j
cmake --install build                      # assembles and checks build/install/VVV.app
```

`cmake --install` fails if any library in the bundle still points outside the
bundle or macOS. The macOS release/signing workflow lives in
`scripts/release-macos.sh`.

## Command-line mode

On Windows `vvvc.exe` is the console companion of `vvv.exe` (same commands,
but `cmd.exe` waits for it, shows its output and returns its exit code); on
Linux and macOS the single `vvv` executable serves both. Without a command
the graphical interface starts; a catalog name alone opens it in the GUI.
Commands are script-friendly, with UTF-8 output and exit codes 0 (success),
1 (command-line error), 2 (operation failed) and 3 (unexpected error):

```powershell
vvvc catalog "D:\Catalogs\Storage.vvv" "D:\" --volume-name "Storage"
vvvc update  "D:\Catalogs\Storage.vvv" "Storage" "D:\"
vvvc list    "D:\Catalogs\Storage.vvv" "Storage" --format json
vvvc search  "D:\Catalogs\Storage.vvv" "+invoice -draft" --mode contains
vvvc export  "D:\Catalogs\Storage.vvv" "Storage" --output "D:\report.csv"
vvvc shell   "D:\Catalogs\Storage.vvv"
```

Available commands: `update`, `catalog`, `remove`, `rename`, `info`, `list`,
`search`, `export`, `backup`, `restore`, `compact`, `convert` and `shell`.
`<command> -h` shows the details of one command. `list` and the shell's
`ls`/`dir` show size, modification time and path by default (`--plain` gives
names or paths only). In the interactive shell Tab completes commands,
options, volumes and folders, and Up/Down recall previous lines; on Linux
and macOS shell lines accept single quotes, double quotes and backslash
escapes (`cd 'Other Dir'`, `cd "Other Dir"` or `cd Other\ Dir`), on Windows
use double quotes. `--format text|json|csv` is available for `list`, `search` and
`info` (`info` reports space as raw byte counts), `-q` suppresses success
messages, and `--log <file>` appends start
and exit lines for scheduled runs. `export --virtual <folder>` exports a
virtual folder (path with `/` between levels), and `--separator` accepts
`,`, `tab` or `|`. `-s <file.ini>` uses a portable settings
file instead of the registry and `-d <folder>` sets the default folder for
file dialogs. On Linux command line commands run without an X11/Wayland
display. See the shipped help page "Command line switches" for the
complete reference.

## Known issues

- macOS: search and cataloging a volume have not been tested through the GUI
  of this build yet.
- Catalog files only ever grow while the Firebird engine keeps pages allocated;
  they do not shrink automatically when drives are deleted. See *Catalog file
  size* below.

## Catalog file size

Like every Firebird database, a catalog grows while data is added; space is
reused for new records but no pages are ever returned to the file system.
Deleting drives does not shrink the file. The proven way to rebuild it at the
optimal size is a backup/restore cycle — the old-catalog conversion works this
way (the large size reductions in testing came from that rebuild), and the
**Compact Database** command in the File menu performs the same cycle on a
current catalog.

## Opening a catalog does not modify it

Local (embedded) catalogs are stored with the database engine's persistent
read-only flag (`hdr_read_only`). A flagged catalog is attached in a mode
where the engine performs no writes at all — no garbage collection, no
transaction inventory updates — so opening, browsing or searching a catalog
leaves the file byte-identical, with an unchanged timestamp.

That matters when catalogs live in a synced folder (Resilio, Dropbox,
OneDrive, …) or are picked up by an incremental backup: previously every open
rewrote a few pages, which made those tools transfer the whole multi-GB file
again.

Editing works as before: the first change switches the flag for the session
(one quick re-attach — no restart, no visible effect), and the catalog is
marked read-only again when you close it or exit the app. If the app is killed
while editing, the next start repairs the flag. Catalogs created by 2.0 and by
the converter are flagged from the start; older ones take one write on their
first open in a 2.0 build. The converter also upgrades its output to the
current schema, so opening it does not write anything.

While a catalog is open, the embedded engine holds it exclusively: starting a
second VVV on the same catalog, or opening it while another program holds it,
reports that the catalog may be in use by another program. Catalogs on a
remote Firebird server are unaffected.

## Security notes

- The app opens no network ports and makes no network connections, unless you
  configure a remote Firebird server in the options.
- Untrusted input reaches C/C++ parsers: audio tags of files on cataloged
  volumes (TagLib), and catalogs (`.vvv`) someone else gives you (Firebird).
  Treat foreign catalogs and crafted media like any other file you open with a
  native app.
- Search terms and names are escaped before they go into SQL; no injection
  path was found.
- The Firebird password in the preferences is only obfuscated. It means
  nothing for local catalogs, but do not store a real password there if you
  connect to a remote Firebird server.
- The bundled libraries (Firebird, wxWidgets, TagLib, image and compression
  libraries) are frozen at build time: rebuild to pick up their security fixes.

## License

Contributors are listed in [CONTRIBUTORS.md](CONTRIBUTORS.md).

GPL v2 or later, see [COPYING](COPYING). Bundled components keep their own
licenses: Firebird (IPL/IDPL), IBPP (`src/ibpp/license.txt`), wxWidgets
(wxWindows Library Licence), TagLib (LGPL 2.1 / MPL 1.1).
