# iFile

让 iOS 自带的“文件”能浏览整个系统的越狱插件，为 iDroid 而做。

## 功能

- 从“我的 iPhone”进入“/”，浏览所有文件夹。系统启动要用到的目录只读，不能改名、移动或删除。
- 文件夹显示大小，按大小排序时文件夹和文件一起排。
- 应用的容器文件夹显示应用的名字和图标。
- 长按 > 权限：查看和修改所有者、群组、其他人的读、写、执行权限。一次一个项目，不递归。
- 支持 `shareddocuments://路径`，直接打开指定文件夹。

## 组成

| 库 | 载入 | 作用 |
|---|---|---|
| `iDroidFiles` | 文件、桌面 | 上面除“权限”外的功能。桌面进程只负责让“文件”能读写其他应用的容器 |
| `iDroidFilePerm` | 文件 | “权限”页面 |
| `iDroidFileProv` | fileproviderd | 避免它在 iDroid 上反复退出，导致“文件”卡住 |

## 注意

这个插件会让“文件”能改动其他应用的数据，删错了无法恢复。

## 安装

装有越狱环境的 iDroid（tiann/iDroid）里，把 `build/` 中的 `.dylib` 和同名 `.plist` 放进 `/var/jb/usr/lib/TweakInject/`，所有者和权限与该目录里的其他插件一致（`.dylib` 为 755，`.plist` 为 644），然后重启 iDroid。删掉这些文件并重启即可卸载。

只在 iDroid 上使用和测试过，没有在真 iPhone 上试过。

## 编译

需要 Linux 或 WSL、Python 3 和 Android NDK（用过 29.0.14206865），不需要苹果的 SDK：

```sh
ANDROID_NDK_HOME=/path/to/ndk ./build.sh
```

`include/` 里是编译用的最小声明，不是苹果的头文件。

## 许可

GPL-3.0-or-later，见 `LICENSE`。
