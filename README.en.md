# iFile

[中文](README.md)

A tweak that lets the Files app of iOS browse the whole system, for jailbroken iPhones and iPads and for [iDroid](https://github.com/tiann/iDroid) (iOS running on an Android phone). It goes with [iStorage](https://github.com/Arlia-Etoile/iStorage). It is not related to the older file manager of the same name.

**Only run on iDroid (iOS 27) so far, not yet on an iPhone or iPad.** Names inside iOS differ between versions, so a feature may be missing on others.

## Features

- Browse "/" from On My iPhone. Folders iOS needs to start are read-only.
- Deleted files and folders from elsewhere go to Recently Deleted and can be put back.
- Folder sizes, and sorting by size with folders among the files.
- Names and icons of apps on their container folders.
- Permissions: view and change read, write and execute, one item at a time.
- New File in a folder's "…" menu. It never replaces a file that is there.
- Clean Up: empties `cache`/`Caches`, `tmp` and `log`/`logs` folders of the system and of all apps, and paths you add.
- Viewers and editors for text, Markdown, property lists, SQLite, hex, logs, programs and archives. Formats iOS can preview still open in its own preview. Each save asks first and keeps a backup.
- `shareddocuments://PATH` opens a folder.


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

Copyright (C) 2026 Arlia-Etoile. GPL-3.0-or-later, see `LICENSE`.
