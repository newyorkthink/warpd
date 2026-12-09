# warpd

[中文](#中文) | [English](#english)

A keyboard-driven mouse control tool for Linux/X11 with Smart Hint detection, precise Grid navigation, text-selection editing and a stable x86_64 AppImage.

---

# 中文

## 简介

本仓库基于原版 [warpd](https://github.com/rvaiya/warpd)，重点增强 Linux/X11 下的纯键盘鼠标控制体验。

> **状态说明**：当前版本（`v2.3.29`）已作为**最终功能稳定版本**发布，功能集合已趋于完整，后续不再频繁更新（仅在出现严重缺陷时按需维护）。

当前主要增强包括：

- **Smart Hint**：优先使用 AT-SPI 识别真实可交互控件，失败时自动回退到 OpenCV。
- **Grid / 精确定位**：2×2 区域递归定位、方向二分、固定字号按键提示和多级 `Backspace` 回退。
- **文本选择与编辑**：支持拖拽选择、复制、粘贴和编辑选中文本。
- **X11 输入与 Fcitx5 兼容**：改善中文输入和键盘抓取场景。
- **稳定 AppImage**：提供 Linux/X11 x86_64 单文件版本，内置运行所需的主要依赖。

## 稳定 AppImage

最新稳定版本：

- https://github.com/newyorkthink/warpd/releases/latest

Release 产物格式：

```text
warpd.AppImage
```

下载后安装：

```bash
# 指定刚下载的 AppImage 文件名。
APPIMAGE="warpd.AppImage"

# 赋予 AppImage 执行权限。
chmod +x "$APPIMAGE"

# 安装为系统命令 /usr/local/bin/warpd。
sudo install -m755 "$APPIMAGE" /usr/local/bin/warpd
```

AppImage 面向 **Linux/X11 x86_64**，并打包 OpenCV、GTK3 编辑对话框、xclip 和 Fcitx5 GTK3 runtime 等组件。

## 核心模式

默认快捷键来自 warpd 内置配置；用户配置可覆盖这些按键。

| 模式 | 默认入口 | 命令行入口 | 作用 |
|---|---|---|---|
| Normal Mode | `Alt+Meta+c` | `warpd --normal` | 连续移动、点击、滚动、拖拽等基础操作 |
| Hint Mode | `Alt+Meta+x` | `warpd --hint` | 使用屏幕 Hint 快速跳转 |
| Grid Mode | `Alt+Meta+g` | `warpd --grid` | 网格 / 二分精确定位 |
| Smart Hint Mode | `Alt+Meta+f` | `warpd --smart-hint` | 自动识别真实 UI 控件并生成 Hint |
| History Mode | — | `warpd --history` | 跳转到历史位置 |
| Screen Mode | `Alt+Meta+s` | `warpd --screen` | 多显示器选择 |

在 Normal Mode 中，默认还可以使用：

- `g`：进入 Grid Mode
- `x`：进入 Hint Mode
- `f` / `z`：进入 Smart Hint Mode
- `;`：进入 History Mode
- `s`：进入 Screen Mode
- `w`：跳转到当前活动窗口中心
- `Ctrl+h / j / k / l`：跳转到当前活动窗口的左 / 下 / 上 / 右边缘

## Grid / 精确定位

Grid Mode 默认将当前屏幕划分为 2×2：

```text
┌─────────┬─────────┐
│    u    │    i    │
│         │         │
├─────────┼─────────┤
│    j    │    k    │
│         │         │
└─────────┴─────────┘
```

默认按键：

- `u`：左上区域
- `i`：右上区域
- `j`：左下区域
- `k`：右下区域
- `W`：保留当前区域的上半部分
- `A`：保留当前区域的左半部分
- `S`：保留当前区域的下半部分
- `D`：保留当前区域的右半部分
- `Backspace`：恢复上一步 Grid 区域和鼠标位置，可连续回退
- `m` / `,` / `.`：左键 / 中键 / 右键
- `Esc`：退出

Grid 的 `u / i / j / k` 提示使用**固定可读字号**和**半透明背景**。Grid 缩小时字体不会跟着缩小；只有当前小格已经容纳不下完整标签时，提示才自动隐藏。区域历史最多保留 64 层。

这种模式适合 Canvas、图片编辑器、自绘控件等 Smart Hint 无法直接识别目标的位置。

## Smart Hint 检测与操作

Linux/X11 下自动执行以下检测链：

1. 启用并查询桌面 AT-SPI accessibility service。
2. 使用 PID、进程关系、窗口标题、WM_CLASS 和几何位置，将 X11 当前活动窗口匹配到对应 AT-SPI 窗口。
3. 收集链接、按钮、输入框、菜单项、标签页等真实可交互控件，过滤纯静态文本节点并按可见区域裁剪。
4. 拒绝只暴露应用顶层框架、没有实际控件的 root-only 结果。
5. AT-SPI 不完整或不可用时，自动回退到 OpenCV 视觉检测。

渲染时自动将当前高亮标签反色置顶，对重叠标签仅微调显示位置而不改变实际点击坐标，并在窗口边缘自动避让显示 `AT-SPI` / `OpenCV` 状态徽章。OpenCV 候选数量和几何条件经过限制，避免整屏出现过多无意义标签。

默认交互按键（`smart_hint_mode` 默认为 `numeric`，支持输入数字标签或控件文字模糊过滤；也可改为 `alphabet` 字母标签模式）：

- `↑` / `↓` 或 `Ctrl+p` / `Ctrl+n`：循环切换当前高亮候选
- `Space`：移动到高亮目标并切回 Normal Mode（不点击）
- `Enter`：左键点击高亮目标并退出
- `Shift+Enter`：右键点击高亮目标并退出
- `Alt+Enter`：中键点击高亮目标并退出
- `Ctrl+Shift+Enter`：双击高亮目标并退出
- `Alt+Shift+Enter`：三击高亮目标并退出
- `Ctrl+d`：将高亮目标设为拖拽起点，再选择目标标签完成起止拖拽（空筛选下按 `Backspace` 可取消起点选择）
- `Ctrl+Enter`：左键点击高亮目标后自动重新检测（适合连续点击）
- `Tab`：在 `Auto (AT-SPI)` 与 `OpenCV` 引擎之间手动切换
- `Ctrl+r`：重新执行当前窗口元素检测
- `Backspace` / `Ctrl+u`：退格 / 清空当前筛选输入
- `Esc`：退出 Smart Hint

### Linux/X11 无障碍环境说明

GTK、Qt 及 Firefox 系应用在非 GNOME 桌面下建议在 `/etc/environment` 中配置以下变量并重新登录，以便默认开启完整 AT-SPI 控件树：

```text
ACCESSIBILITY_ENABLED=1
QT_ACCESSIBILITY=1
QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1
```

Chromium / Vivaldi 等浏览器在非 GNOME 桌面下如需使用 AT-SPI，可附加 `--force-renderer-accessibility` 启动参数；未开启时会自动回退到 OpenCV。

## 文本选择与编辑

在 Normal Mode 中：

- `v`：开始 / 结束拖拽选择
- `y`：复制当前选择
- `p`：粘贴剪贴板内容
- `c`：复制并离开选择模式
- `i`：读取当前选择，在编辑对话框中修改后粘贴结果

X11 下选中文本直接从 PRIMARY selection 读取，不依赖向目标应用注入复制快捷键。

## 配置

默认配置文件位置：

```text
$XDG_CONFIG_HOME/warpd/config
~/.config/warpd/config
```

查看全部可配置选项：

```bash
# 输出 warpd 支持的全部配置项。
warpd --list-options
```

查看可用于按键绑定的合法键名：

```bash
# 输出可用于配置文件的按键名称。
warpd --list-keys
```

常用 Grid 配置项包括：

```text
grid_nr: 2
grid_nc: 2
grid_keys: u i j k
grid_cut_up: W
grid_cut_left: A
grid_cut_down: S
grid_cut_right: D
hint_undo: backspace
```

常用 Smart Hint 与窗口定位配置项包括：

```text
smart_hint_mode: numeric
smart_hint_auto_click: 0
smart_hint_toggle_engine: tab
smart_hint_refresh: C-r
smart_hint_triple_click: A-S-enter
smart_hint_drag: C-d
window_center: w
window_left: C-h
window_down: C-j
window_up: C-k
window_right: C-l
```

## 源码安装

自动安装当前 `master`：

```bash
# 下载并执行仓库自带安装脚本。
curl -fsSL https://raw.githubusercontent.com/newyorkthink/warpd/master/install.sh | sh
```

安装指定 Release：

```bash
# 将 <version> 替换为需要安装的标签，例如 v2.x.x。
curl -fsSL https://raw.githubusercontent.com/newyorkthink/warpd/master/install.sh | WARPD_VERSION=<version> sh
```

手动构建 Linux/X11 + OpenCV：

```bash
# 克隆源码。
git clone https://github.com/newyorkthink/warpd.git

# 进入源码目录。
cd warpd

# 构建 X11 + OpenCV 版本。
make -j"$(nproc)" OPENCV_ENABLE=1 DISABLE_WAYLAND=1

# 安装到系统。
sudo make install
```

## Smart Hint 诊断

```bash
# 执行一次 Smart Hint 检测并将识别到的元素输出到标准输出。
warpd --debug-smart-hint

# 运行一次交互式 Smart Hint，并保存完整日志。
warpd --smart-hint 2>&1 | tee /tmp/warpd-smart-hint.log
```

正常情况下会看到 AT-SPI 成功检测，或 AT-SPI 失败后自动切换 OpenCV。终端、Canvas、自绘 UI、浏览器中 accessibility tree 不完整的页面发生 OpenCV fallback 属于正常情况。

## 限制

- 稳定 AppImage 当前仅面向 Linux/X11 x86_64。
- AT-SPI 精度取决于目标应用是否提供完整 accessibility tree。
- OpenCV 兼容范围更广，但无法始终判断视觉元素是否真正可点击。
- Wayland 受 compositor 安全模型限制，不包含在当前稳定 AppImage 目标中。
- 多显示器热插拔仍受原 warpd 平台实现限制。

## 维护状态

- 本仓库已于 `v2.3.29` 达到**最终稳定版本**，Linux/X11 下的 Smart Hint、Grid 二分定位、Normal Mode 窗口跳转、文本选择编辑与稳定 AppImage 均已完成并经实机验证。
- 后续不再频繁迭代或新增大型特性（如 OCR、Scroll Hint、宏/Workflow 等重型功能），仅在出现影响可用性的严重问题时按需修复。

## 开发说明

- Linux/X11 的生产 AT-SPI 匹配器位于 `src/platform/linux/atspi-x11-detector.c`。
- Smart Hint 主流程、输入处理、标签渲染与避让位于 `src/smart_hint.c` 和 `src/smart_hint/`。
- Normal Mode 窗口定位逻辑位于 `src/normal.c`。
- Grid 的区域历史、二分定位和标签布局位于 `src/grid.c`。
- X11 Hint / Grid 标签绘制位于 `src/platform/linux/X/hint.c`。
- 配置默认值位于 `src/config.c`。
- 详细命令行和配置说明见 [warpd.1.md](warpd.1.md)。
- 项目历史见 [CHANGELOG.md](CHANGELOG.md)。

## License

见 [LICENSE](LICENSE)。

---

# English

## Overview

This repository is based on the original [warpd](https://github.com/rvaiya/warpd) and focuses on a keyboard-driven pointer workflow for Linux/X11.

> **Maintenance status**: `v2.3.29` is the **final feature-complete stable release**. The repository is now in maintenance mode and will no longer receive frequent updates (critical bug fixes only if needed).

Main additions in this fork:

- **Smart Hint**: detects real interactive controls through AT-SPI first and automatically falls back to OpenCV when needed.
- **Grid / precision navigation**: recursive 2×2 selection, directional bisection, fixed-size key labels and multi-step `Backspace` undo.
- **Text selection and editing**: drag selection, copy, paste and edit-selected-text workflow.
- **X11 input and Fcitx5 compatibility**: improved keyboard-grab and Chinese input scenarios.
- **Stable AppImage**: a Linux/X11 x86_64 single-file build with the main runtime dependencies bundled.

## Stable AppImage

Latest stable release:

- https://github.com/newyorkthink/warpd/releases/latest

Release asset format:

```text
warpd.AppImage
```

Install the downloaded AppImage:

```bash
# Set the downloaded AppImage file name.
APPIMAGE="warpd.AppImage"

# Make the AppImage executable.
chmod +x "$APPIMAGE"

# Install it as /usr/local/bin/warpd.
sudo install -m755 "$APPIMAGE" /usr/local/bin/warpd
```

The AppImage targets **Linux/X11 x86_64** and bundles OpenCV, the GTK3 edit dialog, xclip, the Fcitx5 GTK3 runtime and other required runtime components.

## Main modes

The keys below are built-in defaults and can be overridden by user configuration.

| Mode | Default activation | CLI entry | Purpose |
|---|---|---|---|
| Normal Mode | `Alt+Meta+c` | `warpd --normal` | Continuous movement, clicking, scrolling and dragging |
| Hint Mode | `Alt+Meta+x` | `warpd --hint` | Fast navigation with screen hints |
| Grid Mode | `Alt+Meta+g` | `warpd --grid` | Grid / bisection precision targeting |
| Smart Hint Mode | `Alt+Meta+f` | `warpd --smart-hint` | Detect real UI controls and generate hints |
| History Mode | — | `warpd --history` | Revisit recorded pointer targets |
| Screen Mode | `Alt+Meta+s` | `warpd --screen` | Select a monitor in multi-screen setups |

From Normal Mode, the default sub-mode keys are:

- `g`: Grid Mode
- `x`: Hint Mode
- `f` / `z`: Smart Hint Mode
- `;`: History Mode
- `s`: Screen Mode
- `w`: jump to the center of the active window
- `Ctrl+h / j / k / l`: jump to the left / bottom / top / right edge of the active window

## Grid / precision navigation

Grid Mode starts with a 2×2 screen division:

```text
┌─────────┬─────────┐
│    u    │    i    │
│         │         │
├─────────┼─────────┤
│    j    │    k    │
│         │         │
└─────────┴─────────┘
```

Default controls:

- `u`: upper-left cell
- `i`: upper-right cell
- `j`: lower-left cell
- `k`: lower-right cell
- `W`: keep the upper half of the current region
- `A`: keep the left half of the current region
- `S`: keep the lower half of the current region
- `D`: keep the right half of the current region
- `Backspace`: restore the previous Grid region and pointer position; can be repeated
- `m` / `,` / `.`: left / middle / right mouse button
- `Esc`: exit

The `u / i / j / k` overlays use a **fixed readable font size** on a **translucent background**. The font does not shrink with the Grid; labels disappear only when the current cell can no longer contain the full overlay. Up to 64 Grid history states are retained.

This mode is useful for canvases, image editors and custom-drawn interfaces where Smart Hint cannot identify the exact target.

## Smart Hint detection and controls

On Linux/X11 the detector automatically follows this chain:

1. Enable and query the desktop AT-SPI accessibility service.
2. Match the active X11 window to its AT-SPI window using PID, process relationships, title, WM_CLASS and geometry.
3. Collect real interactive controls such as links, buttons, inputs, menu items and tabs while filtering static-text nodes and clipping to visible bounds.
4. Reject root-only accessibility results that expose only the application frame.
5. Fall back to OpenCV visual detection when AT-SPI is incomplete or unavailable.

During rendering, the highlighted hint is drawn on top with inverted colors, overlapping labels are nudged visually without altering click target coordinates, and the `AT-SPI` / `OpenCV` status badge automatically picks a low-occlusion edge anchor. OpenCV candidates are capped and geometry-filtered to avoid flooding the screen with low-value labels.

Default controls (`smart_hint_mode` defaults to `numeric`, supporting numeric labels plus fuzzy text filtering; set `alphabet` for classic letter labels):

- `Up` / `Down` or `Ctrl+p` / `Ctrl+n`: cycle through highlighted candidates
- `Space`: move pointer to the highlighted target and drop to Normal Mode without clicking
- `Enter`: left-click the highlighted target and exit
- `Shift+Enter`: right-click the highlighted target and exit
- `Alt+Enter`: middle-click the highlighted target and exit
- `Ctrl+Shift+Enter`: double-click the highlighted target and exit
- `Alt+Shift+Enter`: triple-click the highlighted target and exit
- `Ctrl+d`: set the highlighted hint as drag start, then select a target hint to drop (`Backspace` with empty filter cancels drag start)
- `Ctrl+Enter`: left-click and immediately re-detect hints for chained clicks
- `Tab`: toggle between `Auto (AT-SPI)` and `OpenCV`
- `Ctrl+r`: re-run detection for the active window
- `Backspace` / `Ctrl+u`: delete one character / clear filter input
- `Esc`: exit Smart Hint

### Linux/X11 accessibility setup

On non-GNOME desktops, adding the following environment variables to `/etc/environment` and re-logging in enables full AT-SPI accessibility trees for GTK, Qt and Firefox-based applications:

```text
ACCESSIBILITY_ENABLED=1
QT_ACCESSIBILITY=1
QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1
```

Chromium-based browsers (such as Vivaldi) on non-GNOME desktops require `--force-renderer-accessibility` to expose DOM elements over AT-SPI; otherwise warpd falls back to OpenCV automatically.

## Text selection and editing

From Normal Mode:

- `v`: start / finish drag selection
- `y`: copy the current selection
- `p`: paste clipboard contents
- `c`: copy and leave selection mode
- `i`: read the current selection, edit it in the bundled dialog, then paste the result

On X11, selected text is read directly from the PRIMARY selection instead of relying on injected copy shortcuts.

## Configuration

Default configuration paths:

```text
$XDG_CONFIG_HOME/warpd/config
~/.config/warpd/config
```

List all configurable options:

```bash
# Print all warpd configuration options.
warpd --list-options
```

List valid key names:

```bash
# Print key names accepted by the configuration parser.
warpd --list-keys
```

Common Grid options:

```text
grid_nr: 2
grid_nc: 2
grid_keys: u i j k
grid_cut_up: W
grid_cut_left: A
grid_cut_down: S
grid_cut_right: D
hint_undo: backspace
```

Common Smart Hint and window-navigation options:

```text
smart_hint_mode: numeric
smart_hint_auto_click: 0
smart_hint_toggle_engine: tab
smart_hint_refresh: C-r
smart_hint_triple_click: A-S-enter
smart_hint_drag: C-d
window_center: w
window_left: C-h
window_down: C-j
window_up: C-k
window_right: C-l
```

## Source installation

Install current `master` automatically:

```bash
# Download and run the repository installer.
curl -fsSL https://raw.githubusercontent.com/newyorkthink/warpd/master/install.sh | sh
```

Install a specific release:

```bash
# Replace <version> with a release tag such as v2.x.x.
curl -fsSL https://raw.githubusercontent.com/newyorkthink/warpd/master/install.sh | WARPD_VERSION=<version> sh
```

Manual Linux/X11 + OpenCV build:

```bash
# Clone the repository.
git clone https://github.com/newyorkthink/warpd.git

# Enter the source directory.
cd warpd

# Build the X11 + OpenCV target.
make -j"$(nproc)" OPENCV_ENABLE=1 DISABLE_WAYLAND=1

# Install it system-wide.
sudo make install
```

## Smart Hint diagnostics

```bash
# Run one Smart Hint detection pass and print detected elements to stdout.
warpd --debug-smart-hint

# Run Smart Hint interactively and save detector output.
warpd --smart-hint 2>&1 | tee /tmp/warpd-smart-hint.log
```

A normal run either reports successful AT-SPI detection or automatically switches to OpenCV after an AT-SPI failure. OpenCV fallback is expected for terminals, canvases, custom-drawn interfaces and browser pages with incomplete accessibility trees.

## Limitations

- The stable AppImage currently targets Linux/X11 x86_64 only.
- AT-SPI accuracy depends on the target application exposing a useful accessibility tree.
- OpenCV covers more interfaces but cannot always determine whether a visually detected element is actually clickable.
- Wayland remains constrained by compositor security rules and is not part of the current stable AppImage target.
- Multi-monitor hotplugging remains subject to the original warpd platform limitation.

## Maintenance status

- `v2.3.29` marks the **final feature-complete stable release** for Linux/X11, covering Smart Hint (AT-SPI + OpenCV), Grid bisection, Normal Mode active-window navigation, text selection/editing, and the self-contained AppImage.
- The repository will no longer receive frequent feature updates; heavier features (such as OCR, Scroll Hint, or macro/workflow engines) are intentionally omitted to keep the AppImage fast and lightweight.

## Development notes

- The production Linux/X11 AT-SPI matcher lives in `src/platform/linux/atspi-x11-detector.c`.
- Smart Hint orchestration, input handling, rendering and overlap avoidance live in `src/smart_hint.c` and `src/smart_hint/`.
- Normal Mode active-window navigation lives in `src/normal.c`.
- Grid history, bisection and label layout live in `src/grid.c`.
- X11 Hint / Grid label rendering lives in `src/platform/linux/X/hint.c`.
- Built-in configuration defaults live in `src/config.c`.
- See [warpd.1.md](warpd.1.md) for detailed CLI and configuration documentation.
- See [CHANGELOG.md](CHANGELOG.md) for project history.

## License

See [LICENSE](LICENSE).
