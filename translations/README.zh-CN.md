<!-- translation-source-sha256: 881cc511d9d8aab7 -->
# Balun

[English](../README.md) | [Português](README.pt-BR.md) | [Español](README.es.md) | **简体中文** | [हिन्दी](README.hi.md) | [Français](README.fr.md)

Balun 可以在 Linux 和 Windows 上运行 BooleOS 程序。它把 BooleOS 的 i686 ELF 程序加载到宿主系统的一个普通进程中，并自己响应程序的系统调用（`int 0x80`），因此为 BooleOS 构建的程序可以在终端中运行，不需要虚拟机。需要绘图的程序（例如 Raster）会有一个窗口。

balun（巴伦）是把平衡线路与不平衡线路连接起来的变压器。与它方向相反的孪生项目 Rectifier（在 BooleOS 上运行 Linux 程序）计划在 BooleOS 1.0 之后进行。

## 状态

Balun 0.7.0 实现了 BooleOS 1.0 ABI 的所有系统调用，并在 Linux 和 Windows 上针对 BooleOS 1.0.0-rc.1 进行了测试。文本模式的程序可以工作：`hello`、`init`、`cat`、`forktest` 和 shell（`ls`、`cd`、`mkdir`、`mv`、`cat`、`run`、`ps`、`lspci`、管道、后台程序）。BooleOS 的桌面 Raster 也可以工作，它显示在窗口中，支持键盘和鼠标。BooleOS 的 selftest 所运行的 52 项检查全部通过，BooleOS 保存在 `tools/compat` 中的 1.0 二进制兼容性程序也通过了。除第一个程序外，其他程序崩溃时只会结束该程序。文件支持长文件名，与 BooleOS 1.0 相同。安装程序的磁盘调用会把 Balun 的磁盘看作一个 32 MB 的 FAT16 ATA 磁盘，其卷始终处于挂载状态，所以原始扇区访问和格式化会被拒绝，就像 BooleOS 拒绝对已挂载的磁盘执行这些操作一样，`install` 也会说明这一点；Balun 从不写入原始扇区。

| BooleOS ABI | Balun          | 测试所用版本 |
|-------------|----------------|--------------|
| 0.28        | 0.1.0 至 0.1.1 | BooleOS 0.28.0 |
| 0.29        | 0.2.0          | BooleOS 0.29.0 |
| 0.31        | 0.3.0          | BooleOS 0.31.0，Linux 和 Windows |
| 0.32        | 0.4.0 至 0.5.2 | BooleOS 0.32.0 和 0.33.0，Linux 和 Windows |
| 0.34        | 0.6.0          | BooleOS 0.34.0，Linux 和 Windows |
| 1.0         | 0.7.0          | BooleOS 1.0.0-rc.1，Linux 和 Windows |

每个 Balun 版本都以最新的 BooleOS 版本（BooleOS 的 `stable` 分支）为目标。每当 BooleOS 有新的稳定版，Balun 的 CI 都会针对它运行；只有当该 BooleOS 版本带来 Balun 必须支持的内容（新的 ABI、新增或改变的系统调用）时，才会发布新的 Balun 版本。对 BooleOS 的 `nightly` 只做观察，用来提前了解下一个版本会改变什么。具体步骤见 [CONTRIBUTING.md](../CONTRIBUTING.md)。

每个 BooleOS 程序都带有 ABI 注记。`balun --info PROGRAM` 会打印程序构建时所针对的 ABI。如果程序针对的 ABI 比 Balun 的新，会被拒绝（退出码 126）；在 BooleOS 1.0 之前构建的程序同样会被拒绝，因为 BooleOS 本身也拒绝它：请重新编译，或者将 Balun 0.6.0 与 BooleOS 0.34 搭配使用。与 BooleOS 候选版本配对的 Balun 版本在 GitHub 上是预发布版本，包管理器会停留在它之前的版本。

## 安装

每个版本在 [GitHub 发布页面](https://github.com/BooleSystems/balun/releases)上都有现成的文件：Linux 二进制文件、`.deb`（Debian 12 及更高版本，Ubuntu 24.04 及更高版本）、`.rpm`（Fedora）、`.pkg.tar.zst`（Arch）以及 Windows 文件。在 Arch 上，下载 `.pkg.tar.zst` 并用 `sudo pacman -U balun-X.Y.Z-1-x86_64.pkg.tar.zst` 安装（在 AUR 软件包上线之前，更新版本需要下载新文件）。

在 Windows 上，可以用 [Scoop](https://scoop.sh) 安装和更新：

```
scoop bucket add balun https://github.com/BooleSystems/balun
scoop install balun/balun
```

`scoop update balun` 可以获取新版本。

在 Fedora 上，从 [COPR](https://copr.fedorainfracloud.org/coprs/shannondev/balun/) 安装（等它的第一次构建完成之后）；`dnf upgrade` 可以获取新版本：

```
sudo dnf copr enable shannondev/balun
sudo dnf install balun
```

Arch（AUR）、Debian、Ubuntu 和 openSUSE（OBS）以及 winget 的软件包已在 [packaging/](../packaging/README.md) 中准备好，发布后即可使用。

在 Linux 上，`balun` 和 `balun-gui` 必须位于同一目录（balun 会在自己旁边查找窗口辅助程序）；所有软件包都是这样安排的。

## 应用菜单

软件包（`.deb`、`.rpm`、Arch，以及配合 `make apps` 的 `make install`）还会安装与 Balun 配套的 BooleOS 版本中的程序，并把其中三个放到应用菜单里，与你的其他应用放在一起：在窗口中运行的桌面 **Raster (BooleOS)**，以及在终端中运行的 **BooleOS Shell** 和 **BooleOS Edit**。它们背后是 `balun-app NAME`，它可以运行 `/usr/share/balun/booleos/ramfs.img` 中的任意一个程序（`raster`、`shell`、`edit`、`cat` 等），并使用 Balun 的默认磁盘 `~/BooleOS`（见下文“磁盘”一节）。

在 Windows 上，Scoop 会把同样的三个程序放到开始菜单（Scoop Apps）中，`balun-app NAME` 也可以在终端中使用；磁盘是 `%USERPROFILE%\BooleOS`。

从源代码检出目录安装：

```
tools/fetch-booleos.sh booleos-src      # 配对的 BooleOS 版本
make && make gui && make apps BOOLEOS=booleos-src
sudo make install PREFIX=/usr
```

## 试用 Raster

每个版本还提供 `balun-guests-A.B.C.zip`：其中有测试 Balun 时所用的 BooleOS 版本的程序（Raster、shell、`edit`、`cat` 等）以及它们启动时使用的 ramfs 镜像，所以不需要构建任何东西。解压后，在解压出的目录中运行：

```
balun --ramfs ramfs.img raster.bapp
```

BooleOS 的桌面 Raster 会在窗口中打开。shell 的命令是 `balun --ramfs ramfs.img shell.bapp`；它保存的内容会放到 `~/BooleOS`（从 0.5.0 开始；见“磁盘”一节）。如果安装了软件包（从 0.5.0 开始），它们会出现在应用菜单中：见“应用菜单”一节。

## 构建

在 Linux 上，Balun 是一个静态链接、非 PIE 的 32 位 x86 程序。在 64 位的 Debian 或 Ubuntu 系统上：

```
sudo apt-get install gcc-multilib
make
```

在 Windows 上，请在 MSYS2 MINGW32 shell 中构建（或在 Linux 上用 `make HOST=windows CC=i686-w64-mingw32-gcc` 交叉编译）：

```
pacman -S make python mingw-w64-i686-gcc
make HOST=windows
```

为绘图程序提供窗口的是第二个程序 `balun-gui`，它使用 SDL2 构建，放在 `balun` 旁边；没有它，Balun 只能运行文本模式的程序。

在 Linux 上：

```
sudo apt-get install libsdl2-dev pkg-config
make gui
sudo make install        # 两者都安装到 /usr/local/bin（用 PREFIX=... 更改）
```

在 Windows 上，`balun-gui.exe` 是 64 位程序（它与 `balun.exe` 只共享普通的 32 位字段，而且 MSYS2 提供 64 位 Windows 的 SDL2）：

```
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf
PATH=/mingw64/bin:$PATH make gui HOST=windows
```

要构建 BooleOS 用户程序并运行测试，请让 `BOOLEOS` 指向一个 BooleOS 检出目录（它的 `stable` 分支，即最新版本）：

```
make guests BOOLEOS=../BooleOS
make test
```

`make guests` 在源码树之外把 BooleOS 的 `user/` 程序构建到 `build/guests`，如果安装了 `i686-elf-gcc` 就使用它，否则使用宿主系统的 gcc；BooleOS 源码树中的任何内容都不会改变。`tools/check-abi.sh ../BooleOS` 会把 Balun 中的系统调用编号副本和 ABI 版本与 BooleOS 进行比较。在 Windows 上，`make test HOST=windows` 运行同样的测试；CI 只在 Linux 上构建一次 BooleOS 程序，再交给 Windows 作业使用。CI（`.github/workflows/test.yml`）在每次推送时以及每天一次，在 Linux 和 Windows 上完成以上所有工作，每个系统各运行两遍：

- 针对 BooleOS `stable`：这个作业必须通过，只有通过后才会发布 Balun 版本；
- 针对 BooleOS `nightly`：提前预警。在 BooleOS 开发新的 ABI（新的系统调用、新的 ABI 版本）期间，它可能会失败，但从不阻碍 Balun 的发布；它说明下一个 Balun 版本需要增加什么。

## 使用方法

```
balun [options] PROGRAM [ARG...]
balun --info PROGRAM
```

`PROGRAM` 是这台计算机上的一个文件，或是一个 BooleOS 名称，查找方式与 BooleOS 相同：先查 ramfs，再查磁盘。它后面的内容会合并成一个参数字符串，程序通过 `nos_getarg()` 读取。

| 选项 | 作用 |
|--------|--------------|
| `--disk DIR` | 用来充当 FAT16 磁盘的目录（支持长文件名，不区分大小写） |
| `--temp-disk` | 一个新的空磁盘，会话结束时删除 |
| `--no-disk` | 完全没有磁盘 |
| `--ramfs PATH` | ramfs：一个 `ramfs.img`（由 BooleOS 构建的那种）或一个存放文件的目录 |
| `--timeout SECS` | 在 SECS 秒后结束会话 |
| `--lenient` | 不支持的调用返回 -ENOSYS（-38），而不是停止程序 |
| `--gui MODE` | `auto`、`on` 或 `off`：为绘图程序提供窗口（见下文） |
| `--deny NUM` | 把系统调用 NUM 当作不支持的调用，用来查看程序是否需要它（可重复使用） |
| `--ansi`, `--no-ansi` | 颜色和光标移动（默认：stdout 是终端时开启） |
| `--echo`, `--no-echo` | 回显程序读取的内容（默认：stdin 是终端时开启） |
| `-v`, `--verbose` | 把 BooleOS 的串口日志输出到 stderr |
| `--version` | Balun 的版本和 ABI |

### 磁盘

不使用 `--disk` 时，磁盘是你的主文件夹中的 `BooleOS` 文件夹（`~/BooleOS`，在 Windows 上是 `%USERPROFILE%\BooleOS`），或 `BALUN_DISK` 指定的文件夹。Balun 会在第一次运行时创建它，并放入一个说明其用途的 `README.TXT`，还会用一行文字打印所使用的文件夹。它是一个单独的文件夹，而不是你的主文件夹本身，因为 BooleOS 程序会在磁盘上创建和删除文件（selftest 就会这样做）。你复制到其中的文件，只要文件名能存放在 FAT 磁盘上，就会出现在 BooleOS 中（可打印的 ASCII 字符，不含 `\ / : * ? " < > |` 中的任何一个，不以点或空格结尾；不区分大小写）；程序保存的文件会保留到下次运行。`--temp-disk` 则提供一个用完即弃的磁盘，`--no-disk` 则不提供磁盘，就像没有磁盘的机器一样。

运行 shell：

```
balun --ramfs build/guests/ramfs.img build/guests/shell.bapp
```

Ctrl+C 会像在 BooleOS 上一样传给程序；Ctrl+\ 结束会话。

在窗口中运行 Raster：

```
balun --ramfs build/guests/ramfs.img build/guests/raster.bapp
```

使用 `--gui auto`（默认值）时，如果 `balun-gui` 在 `balun` 旁边，并且有可用的显示环境（在 Linux 上为 `DISPLAY` 或 `WAYLAND_DISPLAY`），Balun 就会启动它。在 Linux 上，如果有 Wayland 会话（GNOME、KDE、COSMIC、sway 等），窗口使用 Wayland，否则使用 X11，而不是采用 SDL 自身的默认做法，即通过 XWayland 使用 X11；如果想自己选择，请设置 `SDL_VIDEODRIVER`（例如 `x11`）。`balun-gui --video-drivers` 列出它的 SDL 所带的驱动，`-v` 显示窗口使用的是哪一个。窗口就是一个 1024x768 的 BooleOS 屏幕：程序接管屏幕（`fb_take`）时打开，程序释放屏幕或结束时隐藏。窗口打开期间，程序从窗口接收按键和鼠标输入，它的文本输出则写入串口日志（`-v`），与 BooleOS 相同。关闭窗口会发送 Esc。使用 `--gui off` 时，或者没有辅助程序或显示环境时，Balun 就是一台处于文本模式的 BooleOS 机器：`fb_info` 返回 -ENODEV，Raster 会提示屏幕处于文本模式。如果无法打开窗口，`--gui on` 会失败。

退出码：第一个程序自己的退出码，或者

| 代码 | 含义 |
|------|---------|
| 124 | `--timeout` 时间已到 |
| 125 | 程序进行了 Balun 不支持的系统调用，或进行了 `--deny` 指定的系统调用（消息中会给出调用编号）。目前 Balun 支持其 ABI 的所有调用，所以这种情况来自较新的程序或 `--deny` |
| 126 | 无法加载程序（ELF 无效，ABI 较新） |
| 127 | 找不到程序 |
| 128+N | 程序崩溃（页错误为 139） |
| 130 | Ctrl+\ |

第一个程序结束时，它留下的仍在运行的程序（后台的 `run`、fork 出的子进程）有 2 秒时间完成工作，之后会被停止。

## 与 BooleOS 的区别

- `pageref` 的结果与 BooleOS 一致：Balun 为每个客户程序页面统计 `fork()` 之后有多少进程共享它，对共享页面的第一次写入会让写入方得到自己的副本（复制由 Linux 完成）。有一点不同：用 `read` 读入缓冲区时，读取方会一次得到整个缓冲区的副本，而 BooleOS 只复制它写入的页面。
- PCI 显示的是测试 BooleOS 所用机器的总线（QEMU 默认的 `pc` 机器：440FX 主桥、PIIX3 ISA 和 IDE、PIIX4 ACPI、VGA），不包括网卡，也没有 BAR。这些设备只有名称：不能对它们进行任何操作。
- 没有 USB 设备和网络设备。由于没有网卡，`icmp_echo` 返回 -ENODEV，`ping` 返回 -1，与没有网卡的 BooleOS 机器相同。
- 帧缓冲始终是 1024x768、32 位。窗口以这个尺寸打开，屏幕放不下时会小一些，并且始终保持 4:3 的比例：调整大小后会恢复这个比例，因此画面会填满窗口，没有黑边（最大化或全屏的窗口仍可能有黑边）。鼠标就是窗口的指针：移动以相对位移的形式传给程序；每当有程序接管屏幕时，Balun 会先把程序的指针移到左上角，再移到窗口指针所在的位置。在窗口上只显示程序自己的指针（Raster 会绘制一个）：宿主系统的光标在那里是隐藏的。
- 第一个程序崩溃会结束会话（在 BooleOS 上，第一个程序就是启动时的 shell）；其他任何程序崩溃时，会打印 BooleOS 的 `[FAULT] stopped` 行，并且只结束该程序。
- `clock(MONOTONIC)` 从 Balun 会话开始时计时，以 10 ms 为一个 tick，与 `uptime` 相同；`clock(REALTIME)` 返回 -ENODEV，与 BooleOS 0.29 相同。
- 失败的调用返回与 BooleOS 相同的负数错误码（`-ENOENT`、`-EBADF`、`-EFAULT` 等；见 `kernel/nos_errno.h`），未知的调用编号返回 -ENOSYS。
- `meminfo` 以及 `ps` 的 RUNS 和 ESP 列是近似值：BooleOS 从自己的内存管理器和调度器得到的数值在 Linux 上并不存在。
- 程序的运行速度取决于宿主系统，因此任何围绕定时器空转的程序（`spintest`）都比在 QEMU 中快得多。

## Balun 的内部结构

代码分为两部分，这样增加第二个宿主操作系统时就不必改动 BooleOS 部分：

```
src/core/         BooleOS 本身，在每个宿主系统上都相同
  abi.h           系统调用编号、限制、ABI 注记
  elf.c           按照 BooleOS 内核的方式检查程序
  guest.c         程序的内存、启动和结束
  pages.c         写时复制的计数，供 pageref 使用
  sys.c           系统调用，以及每个调用在 BooleOS 中的作用
  fs.c            ramfs 和 FAT16 规则（长文件名、占用中的文件）
  console.c       终端上的 VGA 控制台和键盘
  gui.c           帧缓冲和窗口的输入事件
  proc.c          所有客户进程共享的进程表
  main.c          balun 命令
src/host.h        core 对宿主系统的全部需求，除此之外别无其他
src/host/linux/   Linux 宿主层
  cpu.c           捕获 int 0x80（seccomp、SIGSYS）、异常、启动客户代码
  system.c        固定地址的内存、进程、会话监管进程、时间
  files.c         文件、目录和管道
  terminal.c      终端原始输入、stdout 和 stderr
  gui.c           启动 balun-gui
src/host/windows/ Windows 宿主层，文件相同
src/gui/          balun-gui，即窗口程序（SDL2），两个宿主系统使用相同的代码
```

`src/core` 只包含标准 C 头文件和 `host.h`；构建时使用 `-std=c11`，并且不启用 POSIX 定义，因此如果有 Linux 调用混入其中，构建就会失败。`make HOST=<name>` 选择 `src/host/<name>` 目录。

在 Linux 上，每个 BooleOS 进程都是一个 Linux 进程。客户程序映射到它的真实地址（从 0x00800000 开始），seccomp 过滤器会把从 0x08000000 以下发出的每个系统调用转为 SIGSYS，由 Balun 在自己的栈上处理，并传给 `core_syscall()`。BooleOS 的 `fork()` 就是 Linux 的 `fork()`；`exec()` 则启动一个新进程来加载新程序。

在 Windows 上，用户态执行 `int 0x80` 会触发访问冲突，向量化异常处理程序会捕获它并传给 `core_syscall()`。Windows 没有 `fork()`，所以每个 BooleOS 进程都是一个新的 `balun.exe`，以挂起状态启动，在运行之前由父进程填入内容：客户程序的内存、Balun 自己的全局变量（位于单独的节中）、它的堆（位于固定地址的 arena）和共享映射，所有地址都相同，因为 `balun.exe` 链接到固定基址，不使用 ASLR。文件和管道是可继承的句柄，会话的所有进程由一个作业对象管理。详情见 `src/host/windows/win.h`。

窗口是一个单独的程序，这样 `balun` 本身就不依赖 SDL 和宿主系统的图形库。`balun` 和 `balun-gui` 共享一块内存（`src/core/gui.h`）：其中有像素、屏幕的所有者，以及一个存放输入事件的环形缓冲区。每个客户进程都会映射这块内存，因此 `fb_blit` 直接复制到其中，再由 `balun-gui` 显示新的一帧。

## 许可证

Balun 是自由软件，采用 GNU 通用公共许可证第 3 版或（由你选择）任何更高版本（`GPL-3.0-or-later`）；全文见 [LICENSE](../LICENSE)。每个源文件都以 SPDX 行开头。

Copyright (c) 2026 TheShannonDev。Balun 的部分内容依照 BooleOS 内核的代码编写（系统调用行为、ELF 和 ABI 注记检查、FAT16 文件名规则），并保留 BooleOS 的版权。
