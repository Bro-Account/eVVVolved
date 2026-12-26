VVV catalog converter (Windows)
===============================

Converts catalogs created by VVV 1.5 and older (Firebird 2, on-disk structure
ODS 11) into the format used by the current VVV (Firebird 5, ODS 13).

Everything needed is in this folder. No installation and no network access is
required: copy the whole folder to any 64-bit Windows machine and run it there.


Usage
-----

Drag an old catalog file onto convert-old-catalog.cmd, or run it from a Command
Prompt or PowerShell window in this folder:

    convert-old-catalog.cmd "D:\Catalogs\drives.vvv"

The new catalog is written next to the old one as

    D:\Catalogs\drives-fb5.vvv

The original file is never modified.

The new catalog is flagged read-only: that is the storage format of VVV 2.0.
VVV clears the flag transparently while a catalog is being edited; readers
(VVVdroid on Android) then open flagged catalogs without writing a single byte,
so reading a synced catalog never triggers a re-sync.

Optional arguments:

    convert-old-catalog.cmd old.vvv new.vvv     write to a specific file
    convert-old-catalog.cmd old.vvv -Force      overwrite an existing target
    convert-old-catalog.cmd old.vvv -KeepReadWrite
                                                leave the result read-write
                                                (only for app versions without
                                                the read-only toggle)


What it does
------------

1. The old catalog is copied into a temporary folder next to the target.
2. The bundled Firebird 2.5 engine makes a logical backup of the copy.
3. The bundled Firebird 5 gbak restores the backup as an ODS 13 catalog.
4. The row counts of all VVV tables are compared; the new catalog is only kept
   if they match.
5. The catalog schema is upgraded to the current version (the same scripts the
   app would run the first time it opens an older catalog).
6. The new catalog is flagged read-only (the VVV 2.0 storage format).

The temporary folder is removed afterwards. If anything fails, nothing is
written next to the original catalog.


Requirements
------------

- 64-bit Windows 10 or newer.
- Free space next to the target: about twice the size of the catalog.
- The catalog must not be open in VVV or any other program while converting.


Troubleshooting
---------------

"already in the new format"
    The catalog is already ODS 13; nothing to do.

"This catalog was created by Firebird 3 (ODS 12)"
    The file is not from VVV 1.5 or older. This converter handles ODS 10/11.

"The target already exists"
    Pass -Force, or choose another output name.

"The row counts differ"
    The conversion was not kept. The old catalog may be damaged; try opening
    it with VVV 1.5 first.

Antivirus software may inspect the unsigned Firebird binaries on first use and
slow the conversion down. That is expected.


Contents
--------

    convert-old-catalog.cmd    wrapper for Explorer drag & drop / cmd.exe
    convert-old-catalog.ps1    the converter (PowerShell 5.1)
    vvv-struct-update.fdb      schema upgrade scripts (the same file the app uses)
    firebird-2.5\              Firebird 2.5.9 embedded tools:
                                 gbak.exe, isql.exe, fbclient.dll (= fbembed)
    firebird-5\                Firebird 5.0.5 embedded tools:
                                 gbak.exe, gfix.exe, isql.exe, fbclient.dll, engine13

The engines are the official Firebird builds:

    Firebird-2.5.9.27139-0_x64.zip        (GitHub, tag R2_5_9)
    Firebird-2.5.9.27139-0_x64_embed.zip  (GitHub, tag R2_5_9)
    Firebird 5.0.5                        (firebird-5.0.5-x64)

The folder is trimmed to the files gbak/isql need; the full installers,
documentation and ICU data files are not included.


Licenses
--------

The Firebird binaries are distributed under the Initial Developer's Public
License (IDPL) and the Interbase Public License (IPL). The license texts are in
firebird-2.5\ and firebird-5\. VVV itself is covered by the license in the VVV
source tree.
