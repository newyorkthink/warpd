# warpd

[中文](#中文) | [English](#english)

A keyboard-driven mouse control tool for Linux/X11 with Smart Hint detection, scrollable-region targeting, precise Grid navigation, text-selection editing and a stable x86_64 AppImage.

---

# 中文

## 简介

本仓库基于原版 [warpd](https://github.com/rvaiya/warpd)，重点增强 Linux/X11 下的纯键盘鼠标控制体验。

当前主要增强包括：

- **Smart Hint**：优先使用 AT-SPI 识别真实可交互控件，失败时自动回退到 OpenCV。
- **Scroll Hint**：选择指定的可滚动区域，用键盘滚动后保持鼠标原位置不变。
- **Grid / 精确定位**：2×2 区域递归定位、方向二分、固定字号按键提示和多级 `Backspace` 回退。
- **文本选择与编辑**：支持拖拽选择、复制、粘贴和编辑选中文本。
- **X11 输入与 Fcitx5 兼容**：改善中文输入和键盘抓取场景。
- **稳定 AppImage**：提供 Linux/X11 x86_64 单文件版本，内置运行所需的主要依赖。

## 稳定 AppImage

最新稳定版本：

- https://github.com/newyorkthink/warpd/releases/latest

Release 产物格式：

```text
warpd-<version>-x86_64.AppImage
```

下载后安装：

```bash
# 指定刚下载的 AppImage 文件名。
APPIMAGE="warpd-<version>-x86_64.AppImage"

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
| Scroll Hint Mode | Normal Mode：`w` | `warpd --scroll-hint` | 选择并滚动指定区域，不改变鼠标最终位置 |
| History Mode | — | `warpd --history` | 跳转到历史位置 |
| Screen Mode | `Alt+Meta+s` | `warpd --screen` | 多显示器选择 |

在 Normal Mode 中，默认还可以使用：

- `g`：进入 Grid Mode
- `x`：进入 Hint Mode
- `f`：进入 Smart Hint Mode
- `w`：进入 Scroll Hint Mode
- `;`：进入 History Mode
- `s`：进入 Screen Mode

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

## Smart Hint 检测

Linux/X11 下自动执行以下检测链：

1. 启用并查询桌面 AT-SPI accessibility service。
2. 使用 PID、进程关系、窗口标题、WM_CLASS 和几何位置，将 X11 当前活动窗口匹配到对应 AT-SPI 窗口。
3. 收集链接、按钮、输入框、菜单项、标签页等真实可交互控件。
4. 拒绝只暴露应用顶层框架、没有实际控件的 root-only 结果。
5. AT-SPI 不完整或不可用时，自动回退到 OpenCV 视觉检测。

OpenCV 候选数量和几何条件经过限制，避免整屏出现过多无意义标签。

## Scroll Hint / 指定区域滚动

Scroll Hint 面向同一窗口内存在多个滚动面板的场景，例如 Obsidian 的文件列表、正文和右侧目录：

1. 进入 Normal Mode 后按 `w`。
2. warpd 使用 AT-SPI 查找当前活动窗口中的 Scroll Pane、Viewport、Document、List、Tree、Table 等容器。
3. 输入对应的 `A / B / C...` Hint 选择区域；即使只有一个区域，也会显示 `A` 并等待选择。
4. 使用 `j / k` 向下 / 向上滚动，使用 `h / l` 向左 / 向右滚动，按 `Esc` 返回 Normal Mode。

普通 Text 内容不生成标签；List、Tree、Table 作为容器保留。几何位置近似重合的容器会合并，并继续应用 `160×120` 最小尺寸与最多 8 个候选限制，避免恢复成满屏标签。滚动按键按下时，warpd 会在内部临时把滚轮事件送到目标区域；松开按键或退出后立即恢复进入该模式前的鼠标坐标。Scroll Hint 不使用 OpenCV 回退，因为仅凭视觉矩形无法可靠判断区域是否真正可滚动；应用未暴露具体滚动容器时，会把当前活动窗口作为候选 `A`。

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

常用 Grid 与 Scroll Hint 配置项包括：

```text
grid_nr: 2
grid_nc: 2
grid_keys: u i j k
grid_cut_up: W
grid_cut_left: A
grid_cut_down: S
grid_cut_right: D
hint_undo: backspace
scroll_hint: w
scroll_hint_up: k
scroll_hint_down: j
scroll_hint_left: h
scroll_hint_right: l
scroll_hint_max_regions: 8
scroll_hint_min_width: 160
scroll_hint_min_height: 120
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
# 运行一次 Smart Hint，并保存检测日志。
warpd --smart-hint 2>&1 | tee /tmp/warpd-smart-hint.log
```

正常情况下会看到 AT-SPI 成功检测，或 AT-SPI 失败后自动切换 OpenCV。终端、Canvas、自绘 UI、浏览器中 accessibility tree 不完整的页面发生 OpenCV fallback 属于正常情况。

## 限制

- 稳定 AppImage 当前仅面向 Linux/X11 x86_64。
- AT-SPI 精度取决于目标应用是否提供完整 accessibility tree。
- OpenCV 兼容范围更广，但无法始终判断视觉元素是否真正可点击。
- Wayland 受 compositor 安全模型限制，不包含在当前稳定 AppImage 目标中。
- 多显示器热插拔仍受原 warpd 平台实现限制。

## 后续计划（暂未实现）

- OCR 文字查找并跳转，后续再评估中英文识别、性能和 AppImage 体积。
- 稳定 Hint 标签，让同一控件尽量保持可记忆的固定标签。
- 简化元素操作：复制 accessibility 暴露的元素文字、截取元素矩形区域。
- 简单声明式 Workflow：串联按键、点击和 Hint 选择；暂不引入完整 JS 平台。

## 开发说明

- Linux/X11 的生产 AT-SPI 匹配器位于 `src/platform/linux/atspi-x11-detector.c`。
- Scroll Hint 的选择与滚动控制位于 `src/scroll_hint.c`。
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

Main additions in this fork:

- **Smart Hint**: detects real interactive controls through AT-SPI first and automatically falls back to OpenCV when needed.
- **Scroll Hint**: selects a scrollable region and scrolls it from the keyboard without changing the pointer's final position.
- **Grid / precision navigation**: recursive 2×2 selection, directional bisection, fixed-size key labels and multi-step `Backspace` undo.
- **Text selection and editing**: drag selection, copy, paste and edit-selected-text workflow.
- **X11 input and Fcitx5 compatibility**: improved keyboard-grab and Chinese input scenarios.
- **Stable AppImage**: a Linux/X11 x86_64 single-file build with the main runtime dependencies bundled.

## Stable AppImage

Latest stable release:

- https://github.com/newyorkthink/warpd/releases/latest

Release asset format:

```text
warpd-<version>-x86_64.AppImage
```

Install the downloaded AppImage:

```bash
# Set the downloaded AppImage file name.
APPIMAGE="warpd-<version>-x86_64.AppImage"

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
| Scroll Hint Mode | Normal Mode: `w` | `warpd --scroll-hint` | Select and scroll one region while preserving the pointer position |
| History Mode | — | `warpd --history` | Revisit recorded pointer targets |
| Screen Mode | `Alt+Meta+s` | `warpd --screen` | Select a monitor in multi-screen setups |

From Normal Mode, the default sub-mode keys are:

- `g`: Grid Mode
- `x`: Hint Mode
- `f`: Smart Hint Mode
- `w`: Scroll Hint Mode
- `;`: History Mode
- `s`: Screen Mode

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

## Smart Hint detection

On Linux/X11 the detector automatically follows this chain:

1. Enable and query the desktop AT-SPI accessibility service.
2. Match the active X11 window to its AT-SPI window using PID, process relationships, title, WM_CLASS and geometry.
3. Collect real interactive controls such as links, buttons, inputs, menu items and tabs.
4. Reject root-only accessibility results that expose only the application frame.
5. Fall back to OpenCV visual detection when AT-SPI is incomplete or unavailable.

OpenCV candidates are capped and geometry-filtered to avoid flooding the screen with low-value labels.

## Scroll Hint / targeted scrolling

Scroll Hint is designed for windows with several independently scrollable panes, such as an Obsidian file list, document and outline:

1. Enter Normal Mode and press `w`.
2. warpd uses AT-SPI to find Scroll Pane, Viewport, Document, List, Tree, Table and similar containers in the active window.
3. Type the corresponding `A / B / C...` hint to select a region. Even a single region is shown as `A` and waits for selection.
4. Use `j / k` to scroll down / up, `h / l` to scroll left / right, and `Esc` to return to Normal Mode.

Plain Text content does not create labels, while List, Tree and Table containers remain eligible. Near-identical rectangles are merged, and the `160×120` minimum size plus eight-candidate cap remain in force to prevent another full-screen label flood. While a scroll key is held, warpd temporarily routes wheel events through the selected region. Releasing the key or leaving the mode restores the pointer coordinates recorded on entry. Scroll Hint deliberately has no OpenCV fallback because a visual rectangle alone cannot safely establish scrollability; when an application exposes no specific scroll container, the active window is shown as candidate `A`.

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

Common Grid and Scroll Hint options:

```text
grid_nr: 2
grid_nc: 2
grid_keys: u i j k
grid_cut_up: W
grid_cut_left: A
grid_cut_down: S
grid_cut_right: D
hint_undo: backspace
scroll_hint: w
scroll_hint_up: k
scroll_hint_down: j
scroll_hint_left: h
scroll_hint_right: l
scroll_hint_max_regions: 8
scroll_hint_min_width: 160
scroll_hint_min_height: 120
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
# Run Smart Hint once and save detector output.
warpd --smart-hint 2>&1 | tee /tmp/warpd-smart-hint.log
```

A normal run either reports successful AT-SPI detection or automatically switches to OpenCV after an AT-SPI failure. OpenCV fallback is expected for terminals, canvases, custom-drawn interfaces and browser pages with incomplete accessibility trees.

## Limitations

- The stable AppImage currently targets Linux/X11 x86_64 only.
- AT-SPI accuracy depends on the target application exposing a useful accessibility tree.
- OpenCV covers more interfaces but cannot always determine whether a visually detected element is actually clickable.
- Wayland remains constrained by compositor security rules and is not part of the current stable AppImage target.
- Multi-monitor hotplugging remains subject to the original warpd platform limitation.

## Roadmap (not implemented yet)

- OCR text search and jump, after evaluating multilingual accuracy, performance and AppImage size.
- Stable Hint labels so the same control can retain a memorable label.
- Lightweight element actions for copying accessibility text and capturing an element rectangle.
- Simple declarative workflows chaining keys, clicks and Hint selection; no full JavaScript platform for now.

## Development notes

- The production Linux/X11 AT-SPI matcher lives in `src/platform/linux/atspi-x11-detector.c`.
- Scroll Hint selection and scrolling live in `src/scroll_hint.c`.
- Grid history, bisection and label layout live in `src/grid.c`.
- X11 Hint / Grid label rendering lives in `src/platform/linux/X/hint.c`.
- Built-in configuration defaults live in `src/config.c`.
- See [warpd.1.md](warpd.1.md) for detailed CLI and configuration documentation.
- See [CHANGELOG.md](CHANGELOG.md) for project history.

## License

See [LICENSE](LICENSE).
