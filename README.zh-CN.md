# iFile

[English](README.md) | 简体中文

让 iOS 自带的“文件”能浏览整个系统的越狱插件，适用于已越狱的 iPhone、iPad，以及 [iDroid](https://github.com/tiann/iDroid)（在 Android 手机上运行的 iOS）。配套插件：[iStorage](https://github.com/Arlia-Etoile/iStorage)。与早年同名的文件管理器 iFile 无关。

## 功能

- 从“我的 iPhone”进入“/”，浏览所有文件夹。系统启动要用到的目录只读，不能改名、移动或删除。
- 删除“我的 iPhone”以外的文件和文件夹时，默认移入“文件”自带的“最近删除”（当回收站未禁用时），并支持从“最近删除”恢复到原目录。
- 文件夹显示大小，按大小排序时文件夹和文件一起排。
- 应用的容器文件夹显示应用的名字和图标。
- 长按 > 权限：查看和修改所有者、群组、其他人的读、写、执行权限。一次一个项目，不递归。
- 默认显示文件扩展名，仍可在“显示选项”里关掉。
- 新建文件：在文件夹的“…”菜单里，位于“新建文件夹”下面。填好名称后建一个空文件，名称可以不带扩展名，重名时不会覆盖已有的文件。系统启动要用到的目录、应用的总文件夹里不能新建。
- 清理（“浏览”页面右上角的刷子按钮）：默认清理系统与所有应用中的 `cache`/`Caches`、`tmp`、`log`/`logs` 目录，也支持自定义清理路径和文件（弹窗填写路径，或在文件浏览器中长按文件/文件夹添加到清理路径）。清理功能直接永久删除，不放进回收站。数据库、登录信息、iCloud 与健康数据、应用在“文件”里显示的文稿和一小时内改动过的文件会保留。代码仓库（含 `.git` 等）、应用自带的 Linux 系统目录，以及应用在容器顶层自建的其他文件夹不会进入。应用在自己的 `Library` 等目录里用这些名字存放的其他内容会被清掉。清理配置与 iStorage 共用，并在开启 iCloud 云盘时同步。
- 支持 `shareddocuments://路径`，直接打开指定文件夹。

轻点属性列表、SQLite、二进制、日志或程序文件可打开内置查看器。系统可预览的常用格式继续使用系统预览。长按文件选择“打开为…”可指定查看器。文本和属性列表支持编辑，十六进制修改不改变文件长度。保存需确认并备份，备份位于“文件”的 Library/Application Support/iDroidFileOpenBackups，最多 8 份、共 64 MiB。单文件超过 32 MiB 时只读。修改程序、字体、安装包等二进制文件可能使其损坏或签名失效。安装包不提供安装，不执行脚本。

### Markdown

轻点 .md、.markdown、.mdown 或 .mkd 文件，或长按后选择 Markdown。预览支持标题、粗斜体、删除线、引用、任务列表、代码、链接文本和简易表格。图片显示替代文字，不访问网络。点“编辑”修改源码，Aa 提供格式快捷操作，眼睛图标预览修改，保存按钮只写回源码。超过 2 MiB 的文本使用分段只读模式。其他编辑器也沿用相同的确认与备份流程。

### 数据库和压缩包

SQLite 浏览和查询使用只读快照。对已关闭且无活动旁路文件的普通数据库，可在表内点开行和单元格修改标量值。编辑在临时副本完成，确认后保存到原件。结构化编辑限 16 MiB，要求存在唯一行标识。查询结果、二进制字段和视图不提供直接单元格写入。

普通 ZIP、IPA 和未压缩 TAR 中的文本条目可以编辑后写回，限归档 16 MiB、条目 2 MiB。ZIP 写回的条目采用存储模式，保留其他条目。不支持加密、分卷、ZIP64 或带数据描述符的条目写回。其他压缩格式提供解压和原文件字节编辑。

<!-- demo -->
## 逐项演示

在 iDroid 的 iOS 27.2.1 上测试（Pixel 8），还没有在 iPhone 或 iPad 真机上试过。合成一份文档：[iFile.pdf](docs/iFile.pdf)。

### 浏览整个系统

从“我的 iPhone”进入“/”，想去哪就去哪。文件夹显示项目数和大小。

<img src="docs/browse.gif" width="260" alt="浏览整个系统">

### 文件扩展名

默认显示。“显示选项”里仍可开关，选择会保留。

<img src="docs/extensions.gif" width="260" alt="文件扩展名">

### 新建文件

在文件夹的“…”菜单里。名字带不带扩展名都可以，不会覆盖已有的文件。

<img src="docs/new-file.gif" width="260" alt="新建文件">

### 按大小排序

文件夹按实际占用，和文件一起排。

<img src="docs/sort-by-size.gif" width="260" alt="按大小排序">

### 权限

长按项目，选“权限”：所有者、群组和其他人的读、写、执行。

<img src="docs/permissions.gif" width="260" alt="权限">

### Markdown 与文本

轻点看排版效果，点铅笔编辑。保存前会确认，并留备份。

<img src="docs/markdown.gif" width="260" alt="Markdown 与文本">

### SQLite 数据库

逐级查看表、行和单元格。

<img src="docs/sqlite.gif" width="260" alt="SQLite 数据库">

### 属性列表

展开嵌套内容，可修改、可添加。

<img src="docs/plist.gif" width="260" alt="属性列表">

### 清理

点“浏览”页右上角的刷子。清空系统和所有应用的缓存、临时文件和日志，可加自定义路径，直接永久删除。

<img src="docs/clean-up.gif" width="260" alt="清理">

<!-- /demo -->

## 组成

| 库 | 载入 | 作用 |
|---|---|---|
| `iDroidFiles` | 文件、桌面 | 浏览整个文件系统、移入“最近删除”与恢复、文件夹大小、应用名称图标、`shareddocuments://`。桌面进程只负责让“文件”能读写其他应用的容器 |
| `iDroidFilePerm` | 文件 | “新建文件”、“权限”与“清理”页面、长按添加到清理路径 |
| `iDroidFileOpen` | 文件 | 打开为、编辑器、数据库和压缩包浏览 |
| `iDroidFileZstd` | 独立 arm64 进程 | 在 arm64e 进程无法直接加载 arm64 解码库时处理 Zstandard |
| `iDroidFileProv` | fileproviderd | 避免它在 iDroid 上反复退出，导致“文件”卡住。在其他设备上不起作用 |
| `iDroidCloudWait` | 文件、文件选择器、预览 | iCloud 云盘的后台程序不应答时，不再无限等待（否则“文件”黑屏约 20 秒后被系统结束），云盘正常时这一项不起作用。另外，“文件”打开后 1 秒以及在前台时每分钟，请 iCloud 云盘查看一次有没有新变化，收不到推送的设备也能看到其他设备上的改动 |

## 注意

这个插件会让“文件”能改动其他应用的数据，删错了可能无法恢复。清理直接永久删除。用之前请先备份重要数据。

## 安装

从 [Releases](https://github.com/Arlia-Etoile/iFile/releases) 下载，或按下面的“编译”自己生成。用包管理器（Sileo、Zebra 等）安装对应的软件包，然后重启 SpringBoard：

| 越狱类型 | 软件包 |
|---|---|
| rootless（Dopamine、palera1n rootless、iDroid 等） | `ifile_版本_rootless.deb` |
| roothide | `ifile_版本_roothide.deb` |
| rootful（palera1n rootful 等） | `ifile_版本_rootful.deb` |

需要 iOS 15 或更新的系统，以及 ElleKit 或其他能加载插件的环境。库里同时带有 arm64 和 arm64e 两种架构，越狱目录在运行时确定，不写死路径。

也可以手动安装：把 `build/` 中的 `.dylib` 和同名 `.plist` 放进越狱环境的插件目录（iDroid 是 `/var/jb/usr/lib/TweakInject/`），权限分别为 755 和 644。再把 `build/iDroidFileZstd` 放到越狱目录的 `usr/libexec/`，权限 755。

`iDroidFileZstd` 使用越狱环境自带的 `usr/lib/libzstd.1.dylib`，只通过已取消目录链接的临时文件描述符交换数据，不接收要处理的文件的路径。Zstd 支持单文件、tar.zst 和 DEB 内的压缩成员。归档输入和单个解码缓冲区各有 48 MiB 上限，7z 和 RAR 由系统 libarchive 提供，展开缓存上限为 32 MiB。

**目前在 iDroid 的 iOS 27.2.1 上测试（Pixel 8），没有在 iPhone 或 iPad 真机上试过。** 其他系统版本上，系统内部的名称可能不同，个别功能可能不出现。

## 卸载

用包管理器移除。插件留下的这些内容可以在移除**之前**手动删掉：“我的 iPhone”里名为 `iPhone`（在 iDroid 上还有 `Android`）的链接，它们只是指向其他位置的链接，移除插件后不再有用；`/private/var/mobile/Library/iDroidClean`（清理配置）；“文件”的 `Library/Application Support/iDroidFileOpenBackups`（编辑前的备份）。删链接时只删链接本身，不要进入它再删里面的内容。

## 编译

需要 Linux 或 WSL、Python 3 和 Android NDK（用过 29.0.14206865），不需要苹果的 SDK：

```sh
ANDROID_NDK_HOME=/path/to/ndk ./build.sh        # 只编译
ANDROID_NDK_HOME=/path/to/ndk ./build.sh deb    # 同时生成三种软件包
```

测试（需要本机的 clang，在编译之后运行）：`bash tests/run.sh`。它检查查看器的解析代码，以及清理会删什么、留什么。

`include/` 里是编译用的最小声明，不是苹果的头文件。

## 许可

Copyright (C) 2026 Arlia-Etoile。采用 [PolyForm Noncommercial License 1.0.0](LICENSE)：

- **个人使用和其他非商业用途免费。** 可以修改，也可以按同样的条款分享，请保留 `LICENSE` 和 `NOTICE`。
- **商业使用需要付费授权。** 请[提交 issue](https://github.com/Arlia-Etoile/iFile/issues) 联系。

源代码公开，但这不是开源许可证。2026 年 12 月 30 日之前发布的版本仍按 GPL-3.0-or-later 授权。
