# Changelog

## 2.3.29 - 2026-12-09

### Final stable release & Smart Hint drag guards

- Restricted drag-target confirmation in Smart Hint mode to `enter`, `space`, and `C-d`, ignoring unrelated click shortcuts during target selection.
- Prevented `backspace` / `C-u` undo operations from auto-triggering a drag drop when only one candidate remains.
- Updated `README.md` to document `smart_hint_triple_click` / `smart_hint_drag` defaults and mark `v2.3.29` as the final feature-complete stable release (maintenance mode, no frequent updates planned).

## 2.3.28 - 2026-12-09

### Smart Hint triple-click and start-to-end drag

- Added Smart Hint triple-click (`smart_hint_triple_click`, default `A-S-enter`).
- Added Smart Hint start-to-end smooth drag (`smart_hint_drag`, default `C-d`) with `DRAG` status badge feedback and `drag_button` support.

## 2.3.27 - 2026-12-09

### Documentation updates

- Documented Smart Hint controls, `--debug-smart-hint`, Normal Mode active-window navigation, Linux/X11 AT-SPI environment setup, and recent release history across `README.md`, `warpd.1.md`, and `CHANGELOG.md`.

## 2.3.26 - 2026-12-09

### Smart Hint polish

- Filtered non-interactive static-text nodes in Linux/X11 AT-SPI detection.
- Drew highlighted Smart Hint labels on top with inverted foreground/background colors on X11.
- Nudged overlapping Smart Hint labels visually without modifying click target coordinates.
- Placed the `AT-SPI` / `OpenCV` status badge using a 6-anchor minimum-occlusion layout.
- Zero-initialized `struct hint` across hint-mode and screen-mode generators.

## 2.3.25 - 2026-12-09

### Normal Mode window navigation and Smart Hint actions

- Added Normal Mode active-window jumping: `w` (center) and `C-h` / `C-j` / `C-k` / `C-l` (left/bottom/top/right edges).
- Added Smart Hint `A-enter` (middle-click), `C-S-enter` (double-click), and `up` / `down` (`C-p` / `C-n`) candidate highlight cycling.
- Added `z` as an additional Normal Mode Smart Hint entry alongside `f`.

## 2.3.24 - 2026-12-09

### Smart Hint actions, engine toggle and diagnostics

- Added Smart Hint direct click actions (`enter`, `S-enter`, `C-enter` click-and-rehint), `space` move-only selection, and `smart_hint_auto_click`.
- Added `tab` to toggle between Auto (AT-SPI) and OpenCV engines, and `C-r` to refresh detection.
- Added `--debug-smart-hint` to run a single detection pass and print detected elements to stdout.

## 2.3.23 - 2026-12-09

### Smart Hint detection accuracy and X11 resource fixes

- Improved Linux/X11 AT-SPI active-window matching, visible-bounds clipping, and nested wrapper deduplication.
- Fixed X11 window capture and resource handling in the OpenCV fallback detector.

## 2.3.22 - 2026-09-11

### Source installer compatibility

- Fixed POSIX `sh` compatibility and multi-architecture header paths in `install.sh`.

## 2.3.21 - 2026-08-30

### Remove incomplete Scroll Hint

- Removed the Scroll Hint runtime, Normal Mode `w` entry, `--scroll-hint` command and related configuration.
- Restored all affected runtime source files to the stable behavior used before Scroll Hint was introduced.
- Kept Scroll Hint only in the README roadmap until real scrollable regions can be identified reliably.

## 2.3.20 - 2026-08-30

### Stable Scroll Hint targets

- Replaced application-specific AT-SPI container-role guessing with stable active-window geometry targets.
- Show `A`, `B` and `C` at the left, center and right of a normal-width window by default, consistently across Firefox and Electron applications such as Obsidian.
- Kept temporary pointer routing and restoration unchanged.
- Clamped `scroll_hint_max_regions` to 1-3; retained the old minimum-size options only for configuration compatibility.

## 2.3.19 - 2026-08-29

### Scroll Hint selection visibility

- Always display a selectable label, including `A` for a single detected or fallback region.
- Restored List, Tree and Table container candidates while continuing to exclude generic Text content.
- Retained near-duplicate merging, the `160×120` minimum size and the eight-candidate cap to control label density.

## 2.3.18 - 2026-08-29

### Scroll Hint refinement

- Removed the ineffective global `Alt+Meta+r` activation; enter Scroll Hint with `w` from Normal Mode.
- Stopped treating generic Text, List, Tree and Table roles as scrollable containers.
- Merged near-identical nested container rectangles and raised the default size threshold to reduce duplicate labels.
- Reduced the default candidate cap from 64 to 8 while retaining active-window fallback when no explicit container is exposed.

## 2.3.17 - 2026-08-29

### Scroll Hint

- Added AT-SPI scrollable-region detection for Linux/X11.
- Added `--scroll-hint`, global `Alt+Meta+r`, and Normal Mode `w` entry points.
- Added `h/j/k/l` scrolling for the selected region while preserving the original pointer position.
- Kept Scroll Hint AT-SPI-only because OpenCV cannot safely determine whether a visual region is scrollable.

### Documentation and packaging

- Documented future OCR search, stable labels, element actions and declarative workflows without adding their runtime dependencies yet.
- Made the existing AppImage workflow run on every push to `master` and regenerate the man page before packaging.

## 2.3.0 - 2026-07-14

### Smart Hint

- Added strict X11 active-window matching for AT-SPI using PID, process ancestry, process name, title, WM_CLASS and window geometry.
- Prevented unrelated applications with similar geometry from being selected as the active AT-SPI window.
- Enabled the desktop accessibility service automatically before AT-SPI detection.
- Rejected browser and application results that expose only a single top-level frame.
- Kept OpenCV as an automatic fallback for terminals, custom-rendered applications and incomplete accessibility trees.
- Reduced noisy OpenCV results with geometry, edge-density and shape scoring and a maximum of 48 candidates.

### Text editing

- Read selected X11 text directly from the PRIMARY selection.
- Finalized drag selection before opening the editor.
- Improved editor focus and keyboard-grab reliability.
- Returned cleanly to Normal Mode when editing is cancelled.

### Packaging

- Added the stable Linux/X11 x86_64 AppImage build.
- Bundled OpenCV, xclip, the GTK3 edit dialog and the Fcitx5 GTK3 runtime.
- Added bundled-library verification and SHA-256 checksum generation.
- Changed releases from a rolling prerelease to versioned stable releases.
- Consolidated the X11 AT-SPI implementation into one production source file.
- Corrected source-install dependencies and repository URLs.
- Published through the versioned stable tag `v2.3.0`.

## 2.2.0

- Base version used for the Smart Hint and AppImage development cycle.
