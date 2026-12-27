<!-- entry-sha256: 4bf8b81ff9c03021 -->
# 更新日志

<!-- entry-sha256: 6a49ab87c6ffe16a -->
## [未发布]

### 新增

- `translations/` 中提供了葡萄牙语、西班牙语、简体中文、印地语和法语版的 `README.md` 和 `CHANGELOG.md`。

<!-- entry-sha256: 5b4899514f26b5bb -->
## [0.7.0] - BooleOS 1.0 ABI

适用于第一个候选版本 BooleOS 1.0.0-rc.1。和 BooleOS 本身一样，**为 1.0 之前的 BooleOS 构建的程序无法再运行**：请重新编译它们，或继续使用 Balun 0.6.0。

### 新增

- BooleOS 1.0 ABI：`wait_status()` (52)、`stat()` (53)、`dir_read()` (54)、`spawn()` (55)、`sysinfo()` (56) 和 `rename()` (57)。当 Balun 在终端中运行时，带 `NOS_WAIT_CTRL_C` 的 `wait_status()` 会在按下 Ctrl+C 时结束程序。
- 长文件名：1 到 255 个可打印 ASCII 字符，按写入时的原样保存，匹配时不区分大小写，取代了大写的 8.3 文件名。Balun 的磁盘上不存在长文件名的 8.3 别名。
- 键值格式的 ABI note，其中写明程序需要什么（屏幕、SSE2），以及应用目录（`NAME.APP/I686.BAPP`）。
- `SECURITY.md`：如何私下报告漏洞。

### 变更

- 没有该 note 的程序，或为早于 1.0 的 ABI 构建的程序，会被拒绝运行（退出码 126）。
- 与 BooleOS 1.0 一致：`uptime()` (6) 和 `ping()` (37) 已移除；字符串和参数最长 255 字节，并且永远不会被截断（`-ENAMETOOLONG`、`-E2BIG`）；缓冲区过小时 `getarg()` 返回 `-ERANGE`；写入一个没有读取方的管道返回 `-EPIPE`；`gotoxy()` 超出屏幕以及 `pci_find()` 参数大于 0xFFFF 返回 `-EINVAL`。
- BooleOS 程序现在命名为 `NAME.bapp`。
- 分支沿用 BooleOS 的划分方式：`nightly` -> `current` -> `stable`。
- `README.md` 中的状态表按每个 BooleOS ABI 一行排列。

### 测试

- 已在 Linux 和 Windows 上针对 BooleOS 1.0.0-rc.1 测试：selftest 52/52、1.0 兼容性程序，以及拒绝运行一个 0.34 程序。Balun 安装的程序来自 1.0.0-rc.1。

<!-- entry-sha256: 5625adf86cbe9124 -->
## [0.6.0] - BooleOS 0.34 ABI

### 新增

- BooleOS 0.34 ABI：`mem_reserve()` (50)，每个程序在 0x10000000 处可获得一块清零的内存，最大 64 MB，`fork()` 出的子进程会保留它，`exec()` 之后则消失；还有 `sleep()` (51)，至少休眠给定的毫秒数（0 表示让出 CPU）。对该内存块调用 `pageref()` 返回 1。

### 变更

- 在 Windows 上，`balun.exe` 的链接地址由 0x10000000 改为 0x20000000，使 `mem_reserve()` 内存块的地址保持空闲；每个客户进程也会保留这个窗口，`fork()` 会复制它。

### 修复

- README 的状态一节和版本表停在 0.4.0；现在已更新到 0.5.2。

### 测试

- 已在 Linux 和 Windows 上针对 BooleOS 0.34.0 测试：selftest 50/50，以及 0.27 到 0.34 的兼容性程序。Balun 安装的程序来自 0.34.0。

<!-- entry-sha256: a1b45d77787958c8 -->
## [0.5.2] - 窗口上显示程序名称

### 变更

- 窗口标题现在是占用屏幕的程序名称（Raster、Edit 等），而不是 "BooleOS (Balun)"，当另一个程序接管屏幕时标题也会随之改变。
- 窗口的 app id（Wayland）和 WM_CLASS（X11）为 balun-PROGRAM，因此任务栏或 dock 显示的是该程序自己的条目，带有它的名称和图标，而不是 balun-gui。桌面条目中的 StartupWMClass 与之对应。

### 修复

- 在 Windows 上，balun-app.cmd（Scoop 的开始菜单快捷方式）仍然传入空的 --disk，导致在 0.5.0 和 0.5.1 中 Raster、shell 和 edit 因 "--disk : not a directory" 而停止。现在它们使用默认磁盘 %USERPROFILE%\BooleOS，Windows CI 按照 zip 中的布局运行启动器。

### 测试

- 已针对 BooleOS 0.33.0 测试（打标签之前的收尾提交）：与 0.32.0 使用相同的 ABI (0.32) 和相同的用户程序，因此没有新内容需要支持；selftest 48/48。Balun 安装的程序仍是 0.32.0 的。

<!-- entry-sha256: f1c447cd5f53e96e -->
## [0.5.1] - 在窗口上方隐藏宿主机光标

### 修复
- 在 Balun 窗口上方现在只显示 Raster 自己的指针：当鼠标位于窗口上时，balun-gui 会隐藏宿主机的鼠标光标（在 X11、Wayland 和 Windows 上，SDL 只在该区域隐藏它），此前两个光标会同时显示。`window_*` 测试用例会检查这一点（新增 `cursor:` 测试步骤）。
- 发布工作流的 Arch 任务会安装 PKGBUILD 中列出的内容（`depends`、`makedepends`），打包检查也是如此，这样两者就不会出现偏差：0.5.0 的第一次发布运行因缺少 `hicolor-icon-theme` 而中断，该包只有打包检查安装过。

<!-- entry-sha256: 3cc4d1d2dee23e29 -->
## [0.5.0] - 应用菜单、4:3 窗口、默认磁盘

已在 Linux 和 Windows 上针对 BooleOS 0.32.0（稳定版）测试：两者的 selftest 均为 48/48。

### 新增
- 默认磁盘。不带 `--disk` 时，Balun 使用主目录下的 `BooleOS` 文件夹（`~/BooleOS`、`%USERPROFILE%\BooleOS`）或 `BALUN_DISK`；如果它不存在，会连同 `README.TXT` 一起创建，并用一行打印出该文件夹，因此 selftest、shell 和 edit 无需任何选项即可运行。`--temp-disk` 是结束时删除的一次性磁盘，`--no-disk` 是原来的行为。`balun-app` 使用默认磁盘（此前使用 `~/.local/share/balun/disk`）。测试：`default_disk`、`balun_disk_env`、`temp_disk`、`no_disk`。
- 每个发布版本都附带 `balun-guests-A.B.C.zip`，其中是 Balun 所测试的 BooleOS 版本的程序（Raster、shell 及其他）以及它们的 `ramfs.img`，从该 BooleOS 标签构建（`tools/guests-pack.sh`），因此无需工具链即可试用 Raster。README："Try Raster"。
- 应用菜单中的 BooleOS 程序：`.deb`、`.rpm` 和 Arch 软件包，以及在新增的 `make apps` 之后执行的 `make install`，会安装与该 Balun 版本配套的 BooleOS 版本的程序（`tools/booleos-release.sh`，依据 ABI），以及带图标的 Raster、shell 和 edit 桌面条目（`desktop/`）。`balun-app NAME` 使用默认磁盘 `~/BooleOS` 运行它们。在 Windows 上，zip 包将它们放在 `booleos\` 中，并带有 `balun-app.cmd`，Scoop 还会添加开始菜单快捷方式。`tests/desktop.sh`（在 CI 中）校验这些条目并运行它们；软件包任务在安装后检查它们。
- `tools/packaging.py booleos`，并且 `check` 现在也会检查 RPM spec 和 PKGBUILD 中的 BooleOS 版本。

### 变更

- 窗口保持帧缓冲的 4:3 比例，因此画面两侧不再有黑边：它以 1024x768 打开，若屏幕较小则以能容纳的最大 4:3 尺寸打开，调整大小后会恢复为 4:3，除非处于最大化或全屏状态。新增测试步骤 `size:` 和 `winsize:`，`window_*` 用例使用 SDL 的 dummy 驱动、X11（也包括 1280x720 屏幕）和 Wayland 进行检查。
- Scoop 清单安装 Windows zip 包，来自 `packaging/scoop/balun.json`（随发布写入 `bucket/`）。
- 版本号为 0.5.0。

### 变更

- `CONTRIBUTING.md`：发布时将 `[Unreleased]` 条目移到对应版本的标题下。

<!-- entry-sha256: 7ef3be1799a3f64f -->
## [0.4.0] - BooleOS 0.32，软件包

已在 Linux 和 Windows 上针对 BooleOS 0.32.0（稳定版）测试：两者的 selftest 均为 48/48。

### 新增

- ABI 0.32，即 BooleOS 0.32 的安装程序调用：`disk_info` (46)、`disk_io` (47)、`disk_format` (48) 和 `boot_image` (49)，按内核的顺序执行与内核相同的检查。磁盘呈现为 BooleOS 测试所用的 32 MB FAT16 ATA 磁盘，其卷始终处于挂载状态：原始读写和格式化会以 `EBUSY` 拒绝，因此 `install` 会显示 "in use" 消息后停止，任何东西都不会写入原始扇区。不带 `--disk` 时没有磁盘（`ENODEV`）。`boot_image` 给出 `--ramfs` 映像，或按照 `tools/make_ramfs.py` 的方式将 `--ramfs` 目录打包成映像。新增测试用例 `install_mounted` 和 `boot_image_dir`。

- 软件包：面向 Fedora（由 COPR 构建，`.copr/Makefile`）和 openSUSE 的 RPM spec，面向 Debian 和 Ubuntu 的 `debian/`，AUR PKGBUILD（从源码构建的 `balun`，使用发布二进制文件的 `balun-bin`），本仓库中的 Scoop bucket，以及 winget 清单（`packaging/README.md`）。`packaging` 工作流在各自的系统上构建、安装并运行它们。
- 发布工作流：每次 GitHub 发布时添加 Linux 二进制文件、一个 `.deb`、一个 `.rpm` 和一个 Windows zip 包，将这些文件的 sha256 写入清单，并在配置了密钥时将软件包发送到 COPR、AUR、OBS 和 winget。
- `make install`（将两个程序安装到 `$(PREFIX)/bin`）和 `tools/packaging.py`（各软件包的版本号和哈希值）。维护者为 BooleSystems <theshannondev@gmail.com>。
- 每个发布版本还提供 Arch 软件包（`.pkg.tar.zst`，用于 `pacman -U`），使用源码 PKGBUILD 从标签构建。发布工作流可以手动运行并指定 `only_files`，在不改动清单的情况下向已有发布补充缺失的文件。
- Fedora 软件包来自 COPR 项目 `shannondev/balun`（`dnf copr enable shannondev/balun`）；`copr` 工作流可手动请求其构建。

### 修复

- `balun-gui` 可以使用早于 2.24 的 SDL 构建（Ubuntu 22.04 提供 2.0.20）：它通过 `SDL_VIDEODRIVER` 先尝试 Wayland，再使用 SDL 自己的选择。

### 变更

- Scoop 清单只随发布切换到新版本（`tools/packaging.py hashes`），因为 Scoop 直接从 `stable` 安装；`tools/packaging.py version` 让它停留在上一个发布版本。
- `CONTRIBUTING.md`：每当 BooleOS 发布稳定版时，Balun 的 CI 会针对它运行，只有当该版本带来 Balun 需要支持的内容（新的 ABI、新增或变更的系统调用）时，才发布新的 Balun 版本。CI 通过但没有新内容，就意味着不发布 Balun。

<!-- entry-sha256: f57c825f244d2f2e -->
## [0.3.0] - Windows、窗口、BooleOS 0.31

已在 Linux 和 Windows 上针对 BooleOS 0.31.0（稳定版）测试：两者的 selftest 均为 47/47。

### 新增
- Windows 宿主（`src/host/windows/`）：`balun.exe` 是一个 32 位 MinGW-w64 程序，运行与 Linux 上相同的 BooleOS 程序，包括 shell、管道、`fork()` 和 selftest。由一个向量化异常处理程序捕获 `int 0x80`；由于 Windows 没有 `fork()`，每个 BooleOS 进程都是一个新的 `balun.exe`，由其父进程在它运行前填充内容。
- 供绘图程序使用的窗口：`balun-gui`（SDL2，`make gui`）显示一个 1024x768x32 帧缓冲，`fb_info`、`fb_take` 和 `fb_blit` 的行为与 BooleOS 上一致。窗口中的按键和鼠标操作会变成 BooleOS 输入事件，发给占用屏幕的程序。Raster 可以运行。`--gui auto|on|off`；如果没有该辅助程序或没有显示器，Balun 保持文本模式，fb 调用返回 -ENODEV。在 Linux 上，窗口优先使用 Wayland，没有 Wayland 时使用 X11；仍可通过 `SDL_VIDEODRIVER` 选择。
- 测试：使用 SDL 的 dummy 视频驱动在 Balun 下运行 Raster，根据窗口画面进行检查（`tests/raster_check.py`），以及带窗口的 selftest。在 Linux 上，同一测试还在 Xvfb 和无头 weston 上运行（优先 Wayland，没有时用 X11，用户设置的 `SDL_VIDEODRIVER` 优先）。CI 也在 Windows 上运行所有测试，分别针对 BooleOS `stable` 和 `nightly`，并在两种宿主上构建 `balun-gui`。

- `seek` (45)，与 BooleOS 0.31 一致：从开头、当前位置或末尾移动 ramfs 或磁盘文件的读写位置；对管道或屏幕返回 -ESPIPE，超出末尾或早于开头返回 -EINVAL。

### 变更
- ABI 0.31。跟随 BooleOS 0.30：除第一个程序外，任何程序中的 CPU 故障都会打印 BooleOS 的 `[FAULT] stopped` 行，并且只结束该程序（selftest 检查项 44）。
- 跟随 BooleOS 0.31：程序启动时栈上带有 `argc`、`argv` 和空的 `envp`（参数按空格和制表符分割），通用寄存器清零，EFLAGS 中仅 IF 置位，x87 单元处于 `fninit` 之后的状态，MXCSR 为 0x1F80。`getarg` 返回每个进程自己的参数，而不是任意程序最后一次传给 `exec` 的参数。`[EXEC] spawned` 行会显示最初的 esp。
- 对磁盘文件写入会改变 `seek` 从末尾计算时看到的大小。
- 使用宿主 gcc 构建的客户程序启用 `-fno-omit-frame-pointer`：当 GCC 13 以 esp 寻址时，会把 `__builtin_ia32_readeflags_u32` 的结果存到错误的栈槽（selftest 检查项 47 读到 0，而不是启动时的标志）。
- 当某个程序占用屏幕时，它写到控制台的内容只进入串口日志，与 BooleOS 一致。

<!-- entry-sha256: 587a5371c31d5c27 -->
## [0.2.0] - BooleOS 0.29

已针对 BooleOS 0.29.0（稳定版）测试：selftest 42/42。

### 新增
- `clock` (43)：以纳秒为单位的单调时钟，与 `uptime` 一样基于 10 ms 节拍；实时时钟返回 -ENODEV。
- `icmp_echo` (44)：像 BooleOS 一样检查参数并返回 -ENODEV，因为 Balun 没有网卡。
- 测试：BooleOS 的二进制兼容性程序（`tools/compat`，为 0.27、0.28 和 0.29 构建）和 `abicheck` 作为测试用例运行。
- `tools/check-abi.sh` 现在也会将错误码与 `kernel/nos_errno.h` 进行比对。
- CONTRIBUTING.md：每个 Balun 版本都跟随最新的 BooleOS 稳定版，并说明了新版本发布后更新 Balun 的步骤。

### 变更
- ABI 0.29。失败的调用返回 BooleOS 0.29 返回的负错误码（`-ENOENT`、`-EBADF`、`-EFAULT`、`-EINVAL` 等），而不是 -1；未知的调用号和 `--lenient` 返回 -ENOSYS。
- `setcolor` 和 `set_raw_mode` 对超出范围的参数返回 -EINVAL，与 BooleOS 0.29 一致。
- 客户程序链接时带 `-lgcc`，与 BooleOS 0.29 的链接方式相同。

<!-- entry-sha256: 33db42a209403b78 -->
## [0.1.1] - BooleOS selftest 41/41

已针对 BooleOS 0.28.0（稳定版）测试。

### 新增
- `pageref`：Balun 维护与 BooleOS 相同的写时复制引用计数。`fork()` 之后，每个客户页都被共享并设为写保护；首次写入（由程序本身，或由 `read`、`getcwd` 之类的调用）会让写入方获得自己的副本。`src/core/pages.c`。
- PCI：`pci_list`（shell 的 `lspci`）和 `pci_find` 显示 QEMU 默认 `pc` 机型（即 BooleOS 的测试机型）的总线，但不含网卡。
- `--deny NUM`：将某个系统调用当作不支持处理，以查看程序是否需要它。
- 测试：`cowcall`（向共享页写入的调用）、`pci`、`pageref`；selftest 用例现在要求所有检查项通过，且不带 `--lenient`。

### 变更
- CI 运行两次：针对 BooleOS `stable`（必须通过；发布版本来自这里）和针对 BooleOS `nightly`（仅作早期预警，从不阻塞）。

### 修复
- `pci_find` 返回 -1，程序会将其理解为“找到了”。

<!-- entry-sha256: 301d030a592aff46 -->
## [0.1.0] - 第一个版本

在 Linux 上运行 BooleOS 0.28 程序：ELF 加载器、系统调用、ramfs、用作 FAT16 磁盘的目录、终端上的控制台、fork、exec 和管道。已针对 BooleOS 0.28.0-nightly 测试。
