# iFile

English | [简体中文](README.zh-CN.md)

A tweak that lets the Files app of iOS browse the whole system, for jailbroken iPhones and iPads and for [iDroid](https://github.com/tiann/iDroid) (iOS running on an Android phone). It goes with [iStorage](https://github.com/Arlia-Etoile/iStorage). It is not related to the older file manager of the same name.

**Tested on iDroid with iOS 27.2.1, on a Pixel 8. Not yet tried on an iPhone or iPad.** Names inside iOS differ between versions, so a feature may be missing on others.

## Features

- Browse "/" from On My iPhone. Folders iOS needs to start are read-only.
- Deleted files and folders from elsewhere go to Recently Deleted and can be put back.
- Folder sizes, and sorting by size with folders among the files.
- Names and icons of apps on their container folders.
- Permissions: view and change read, write and execute, one item at a time.
- File name extensions are shown by default. View Options can still hide them.
- New File in a folder's "…" menu, with or without an extension. It never replaces a file that is there.
- Clean Up, the brush button on the Browse page: empties `cache`/`Caches`, `tmp` and `log`/`logs` folders of the system and of all apps, and paths you add.
- Viewers and editors for text, Markdown, property lists, SQLite, hex, logs, programs and archives. Formats iOS can preview still open in its own preview. Each save asks first and keeps a backup.
- `shareddocuments://PATH` opens a folder.


<!-- demo -->
## Feature by feature

Tested on iDroid with iOS 27.2.1 (Pixel 8). Not yet tried on an iPhone or iPad. Everything below as one document: [iFile.pdf](docs/iFile.pdf).

### Browse the whole system

Start at "/" from On My iPhone and go anywhere. Folders show how many items they hold and their size.

<img src="docs/browse.gif" width="260" alt="Browse the whole system">

### File name extensions

Shown by default. View Options still has the switch, and the choice is kept.

<img src="docs/extensions.gif" width="260" alt="File name extensions">

### New File

In the "…" menu of a folder. Any name works, with or without an extension, and a file that is there is never replaced.

<img src="docs/new-file.gif" width="260" alt="New File">

### Sort by size

Folders are sorted among the files by what they hold.

<img src="docs/sort-by-size.gif" width="260" alt="Sort by size">

### Permissions

Touch and hold an item, then Permissions: read, write and execute for owner, group and others.

<img src="docs/permissions.gif" width="260" alt="Permissions">

### Markdown and text

Tap to read it formatted, tap the pencil to edit. Saving asks first and keeps a backup.

<img src="docs/markdown.gif" width="260" alt="Markdown and text">

### SQLite databases

Tables, rows and cells.

<img src="docs/sqlite.gif" width="260" alt="SQLite databases">

### Property lists

Open nested values, edit them, add new ones.

<img src="docs/plist.gif" width="260" alt="Property lists">

### Clean Up

The brush button on the Browse page. Empties cache, tmp and log folders of the system and all apps, and paths you add. It deletes for good.

<img src="docs/clean-up.gif" width="260" alt="Clean Up">

<!-- /demo -->

## Before you use it

- The tweak lets Files change other apps' data. Back up what matters to you first.
- **Clean Up deletes for good**, not to Recently Deleted. It keeps databases, sign-in data, iCloud and Health data, documents an app shows in Files, and files changed in the last hour. It does not enter code repositories, Linux systems kept by an app, or other folders an app made at the top of its container. Anything else kept in a folder of those names inside an app's `Library` is deleted.
- Editing programs, fonts or packages may break them or their signature.


## Install

Get the package from [Releases](https://github.com/Arlia-Etoile/iFile/releases), or build it, install it with a package manager (Sileo, Zebra) and restart SpringBoard.

| Jailbreak | Package |
|---|---|
| rootless (Dopamine, palera1n rootless, iDroid) | `ifile_VERSION_rootless.deb` |
| roothide | `ifile_VERSION_roothide.deb` |
| rootful (palera1n rootful) | `ifile_VERSION_rootful.deb` |

It needs iOS 15 or later and ElleKit or another tweak loader. The libraries hold both arm64 and arm64e.

To uninstall, remove the package. Before that you can delete what it leaves behind: the links named `iPhone` (and `Android` on iDroid) in On My iPhone, `/private/var/mobile/Library/iDroidClean`, and `Library/Application Support/iDroidFileOpenBackups` of Files. Delete the links themselves; do not open them and delete what is inside.

## Build

Linux or WSL, Python 3 and the Android NDK (29.0.14206865 was used); no Apple SDK is needed.

```sh
ANDROID_NDK_HOME=/path/to/ndk ./build.sh        # libraries only
ANDROID_NDK_HOME=/path/to/ndk ./build.sh deb    # and the three packages
```

Tests need clang on the computer and run after the build: `bash tests/run.sh`. They cover the parsers of the viewers, and what the clean-up deletes and keeps.

`include/` holds the few declarations the build needs. They are not Apple's headers.

## License

Copyright (C) 2026 Arlia-Etoile. [PolyForm Noncommercial License 1.0.0](LICENSE):

- **Free** for personal and any other noncommercial use. You may change it and pass it on under the same terms; keep `LICENSE` and `NOTICE` with it.
- **Commercial use needs a paid license.** [Open an issue](https://github.com/Arlia-Etoile/iFile/issues) to ask for one.

The source is public, but this is not an open source license. Versions released before 30 December 2026 stay under GPL-3.0-or-later.
