# iFile

让 iOS 自带的“文件”能浏览整个系统的越狱插件，为 iDroid 而做。

## 功能

- 从“我的 iPhone”进入“/”，浏览所有文件夹。系统启动要用到的目录只读，不能改名、移动或删除。
- 删除“我的 iPhone”以外的文件和文件夹时，默认移入“文件”自带的“最近删除”（当回收站未禁用时），并支持从“最近删除”恢复到原目录。
- 文件夹显示大小，按大小排序时文件夹和文件一起排。
- 应用的容器文件夹显示应用的名字和图标。
- 长按 > 权限：查看和修改所有者、群组、其他人的读、写、执行权限。一次一个项目，不递归。
- 清理：默认清理系统与所有应用中的 `cache`/`Caches`、`tmp`、`log`/`logs` 目录，也支持自定义清理路径和文件（弹窗填写路径，或在文件浏览器中长按文件/文件夹添加到清理路径）。清理功能直接永久删除，不放进回收站。清理配置与 iStorage 共用，并在开启 iCloud 云盘时同步。
- 支持 `shareddocuments://路径`，直接打开指定文件夹。

轻点属性列表、SQLite、二进制、日志或程序文件可打开内置查看器。系统可预览的常用格式继续使用系统预览。长按文件选择“打开为…”可指定查看器。文本和属性列表支持编辑，十六进制修改不改变文件长度。SQLite 以只读快照方式打开，可能看不到尚未写回主文件的更改。DEB 和 IPA 仅查看与分享，不执行脚本或安装。

## 组成

| 库 | 载入 | 作用 |
|---|---|---|
| `iDroidFiles` | 文件、桌面 | 浏览整个文件系统、移入“最近删除”与恢复、文件夹大小、应用名称图标、`shareddocuments://`。桌面进程只负责让“文件”能读写其他应用的容器 |
| `iDroidFilePerm` | 文件 | “权限”与“清理”页面、长按添加到清理路径 |
| `iDroidFileOpen` | 文件 | 打开为、编辑器、数据库和压缩包浏览 |
| `iDroidFileZstd` | 独立 arm64 进程 | 在 arm64e 进程无法直接加载 arm64 解码库时处理 Zstandard |
| `iDroidFileProv` | fileproviderd | 避免它在 iDroid 上反复退出，导致“文件”卡住 |

## 注意

这个插件会让“文件”能改动其他应用的数据，删错了无法恢复。

## 安装

装有越狱环境的 iDroid（tiann/iDroid）里，把 `build/` 中的 `.dylib` 和同名 `.plist` 放进 `/var/jb/usr/lib/TweakInject/`，所有者和权限与该目录里的其他插件一致（`.dylib` 为 755，`.plist` 为 644），然后重启 iDroid。删掉这些文件并重启即可卸载。

另将 `build/iDroidFileZstd` 装到 `/var/jb/usr/libexec/iDroidFileZstd`，权限 755，沿用插件的所有者和文件上下文。卸载时一并移除。它使用设备已有的 `/var/jb/usr/lib/libzstd.1.dylib`。解码器仅通过已取消目录链接的临时文件描述符交换数据，不接收文件路径。Zstd 支持单文件、tar.zst 和 DEB 内的压缩成员。归档输入和单个解码缓冲区各有 48 MiB 上限，7z 和 RAR 由系统 libarchive 提供，展开缓存上限为 32 MiB。

只在 iDroid 上使用和测试过，没有在真 iPhone 上试过。

## 编译

需要 Linux 或 WSL、Python 3 和 Android NDK（用过 29.0.14206865），不需要苹果的 SDK：

```sh
ANDROID_NDK_HOME=/path/to/ndk ./build.sh
```

`include/` 里是编译用的最小声明，不是苹果的头文件。

## 许可

GPL-3.0-or-later，见 `LICENSE`。
