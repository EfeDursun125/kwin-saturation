<table>
  <tr>
    <td>
      <img src="./kwin-saturation.svg" width="128" height="128" alt="KWin Saturation" />
    </td>
    <td>
      
# KWin Saturation

A native KWin 6 effect for adjusting vibrance, color temperature, and tint per display.
    </td>
  </tr>
</table>

Adjust desktop saturation and digital vibrance on KDE Plasma 6, including
Wayland sessions. KWin Saturation combines a native KWin effect with
**Digital Vibrance**, a Qt 6 control panel for live adjustments.

- Adjusts saturation in KWin's existing window compositing pipeline without a separate pass.
- Temperature and tint are optional and add one blending pass only on displays that use them.
- Works with GPUs and drivers supported by KWin's compositing backend.

## Requirements

- KWin 6.6 or newer, with its development packages.
- A C++20 compiler, CMake 3.16 or newer, Qt 6, and KDE Frameworks 6 development packages.

Plasma 5 is not supported. Distribution detection alone does not guarantee
compatibility: the installed KWin version must also support the effect's API.

## Quick installation (recommended)

The installer supports **Arch Linux / CachyOS**, **Debian / Ubuntu and compatible
derivatives**, and **Fedora** using their standard package managers.
It installs build dependencies, builds a release version, and installs the
effect, GUI, command-line helper, menu entry, and icons under `/usr`.

Download and extract the repository ZIP, or clone it:

```bash
git clone https://github.com/EfeDursun125/kwin-saturation.git
cd kwin-saturation
```

Run the installer as your normal desktop user:

```bash
chmod +x autoinstall.sh
./autoinstall.sh
```

The installer requests `sudo` access for dependencies and system installation.
Package managers show their normal confirmation prompts. On Arch/CachyOS, it
asks whether to run a full system upgrade first to avoid partial upgrades
(default: yes).

**After installation, log out of KDE Plasma and log back in.** Then open
**Digital Vibrance** from the application menu or run `kwin-saturation-gui`.
Enable **Saturation Boost** in **System Settings → Desktop Effects** if needed
(the category location can vary with the Plasma version).

To preview the commands without installing anything:

```bash
chmod +x autoinstall.sh
./autoinstall.sh --dry-run
```

The installer requires a writable source directory and keeps build files in
`build-autoinstall/`. Run it again after source changes to rebuild and reinstall.
Immutable Fedora variants such as Kinoite require a separate installation
method and are not handled by this script.

## Manual installation

### 1. Install dependencies

Use the command for your distribution. These commands assume KDE Plasma 6 is
already installed; they do not set up a Plasma desktop.

**Arch Linux / CachyOS**

```bash
sudo pacman -Syu --needed base-devel cmake extra-cmake-modules \
    kwin qt6-base qt6-svg qt6-tools kconfig vulkan-headers
```

**Debian / Ubuntu and compatible derivatives with Plasma 6 packages**

```bash
sudo apt-get update
sudo apt-get install build-essential cmake extra-cmake-modules \
    kwin-dev qt6-base-dev qt6-svg-dev qdbus-qt6 libkf6config-dev \
    libvulkan-dev libwayland-dev libdrm-dev
```

Releases whose repositories only provide Plasma 5 cannot build this project.
The automatic installer checks the available `kwin-dev` version before
installing dependencies.

**Fedora (with KWin 6.6 or newer)**

```bash
sudo dnf install gcc-c++ make cmake extra-cmake-modules \
    kwin-devel qt6-qtbase-devel qt6-qtsvg-devel qt6-qttools kf6-kconfig-devel \
    vulkan-headers vulkan-loader-devel
```

### 2. Build and install

From the source directory:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel
sudo cmake --install build
```

**Log out and log back in** so KWin can load the installed effect.

## Usage

### Digital Vibrance control panel

Open **Digital Vibrance** from the application menu:

```bash
kwin-saturation-gui
```

Choose a connector under **Display** and adjust its slider or select a preset.
**Shared default** controls displays without an override and starts at your
existing desktop saturation. **Use shared default** clears the selected
display's saturation override, temperature, and tint. Settings follow the
connector name (such as `DP-1`) across restarts and reconnects. If the selected
display disconnects, it stays selected and is marked disconnected until it
reconnects or you choose another target.
Mirrored monitors that KWin presents as one logical display share its setting.

**Temperature** (warm to cool) and **Tint** (green to magenta) range from -100 to
100, and `0` is neutral. They are set per display and have no shared default, so
select a connector to enable them. Presets change only saturation.

Tray presets apply to the target named in the presets menu. **Enable effect**
pauses or resumes all displays together.
The color strip provides a reference affected by the desktop effect. The chosen
preset is highlighted, and pausing the effect preserves your selected value.
Closing the window keeps the app in the tray when available; **Ctrl+Q** quits.
The panel follows KDE colors, including Matugen/Material 3 schemes exported to
`kdeglobals`, and updates when the system palette changes. It uses a configured
Qt palette when KDE colors are unavailable, then a warm dark palette as a fallback.
Grayscale is the first preset in both the panel and the tray menu.

### Command line

```bash
kwin-saturation 1.25  # boost saturation to 125%
kwin-saturation 1.0   # neutral colors
kwin-saturation 0.75  # reduce saturation to 75%
kwin-saturation 0.0   # grayscale
```

Use the connector names shown in the control panel or by `kscreen-doctor -o`.
For example, to keep one display neutral and boost another:

```bash
kwin-saturation --output DP-1 1.0
kwin-saturation --output HDMI-A-1 1.5
kwin-saturation --output DP-1          # read the effective value
kwin-saturation --output HDMI-A-1 default  # shared saturation, neutral temperature and tint
```

Temperature and tint take whole numbers from -100 to 100 and need a connector:

```bash
kwin-saturation --output DP-1 --temperature -20   # warmer
kwin-saturation --output DP-1 --tint 10           # more magenta
kwin-saturation --output DP-1 --tint              # read the current value
kwin-saturation --output DP-1 --temperature default  # reset only temperature
```

Setting a value from the command line enables Saturation Boost and applies the
change immediately. The helper saves the settings in `kwinrc`.

## How it works

The effect multiplies each window's `WindowPaintData` saturation value during
KWin's paint pass for each output. A window spanning two displays receives
each display's setting on its respective portion. Saturation uses KWin's existing
compositing shader without custom GLSL, an extra texture, or an additional
render pass.

When a display has a nonzero temperature or tint, the effect also blends a color
over the area KWin has just repainted on that display, using one of KWin's
built-in shaders. This can cover the whole screen, for example during desktop
animations. On HDR displays the adjustment is approximate for colors away from
reference white.

Configuration is stored in `kwinrc`:

| Group | Key | Default | Purpose |
| --- | --- | --- | --- |
| `Effect-saturationeffect` | `Saturation` | `1.25` | Saturation multiplier; `1.0` is neutral |
| `[Effect-saturationeffect][Outputs]` | Connector name, e.g. `DP-1` | Shared saturation | Override for this output |
| `[Effect-saturationeffect][Temperature]` | Connector name | `0` | `-100` (warm) to `100` (cool) for this output |
| `[Effect-saturationeffect][Tint]` | Connector name | `0` | `-100` (green) to `100` (magenta) for this output |
| `Effect-saturationeffect` | `Enabled` | `true` | Apply the configured color settings |
| `Plugins` | `saturationeffectEnabled` | Managed by KWin | Load or unload the effect |

## Troubleshooting

**CMake cannot find Vulkan headers**

Install `vulkan-headers` on Arch/CachyOS or Fedora, or `libvulkan-dev` on
Debian/Ubuntu, then rerun the installer or the manual CMake command. This
requirement comes from KWin's exported CMake dependencies.

**CMake cannot find Qt SVG or KWin**

Install the development packages listed above. Ensure that `kwin-dev` or
`kwin-devel` belongs to Plasma 6 and matches your installed KWin.

**The GUI opens, but colors do not change**

Log out and log back in after installation. Check that **Saturation Boost** is
enabled in Desktop Effects and that the GUI's effect toggle is on.

**The effect stops working after a KWin update**

The GUI checks whether KWin has loaded the plugin. If the plugin is missing,
unsupported, or cannot be loaded, it displays an explanation, hides the effect
controls, and disables tray presets. Use **Check again** to retry loading
after fixing the problem. Status is refreshed automatically every five seconds
and when KWin restarts. A neutral saturation value is still a valid loaded effect.

Rebuild and reinstall against the updated KWin development packages, then
log out and log back in. KWin effect APIs can change between versions.

## Uninstall

Keep the build directory used for installation. Review its
`install_manifest.txt`, then remove the files listed there. For the automatic
installer:

```bash
while IFS= read -r path; do
    sudo rm -f -- "$path"
done < build-autoinstall/install_manifest.txt
```

For a manual build, use `build/install_manifest.txt` instead. If installation
created a **Digital Vibrance** desktop shortcut, remove it separately; it is
not included in the manifest. Log out and log back in after uninstalling.
Build dependencies and saved `kwinrc` preferences are kept.

## License

Copyright (C) 2026 EfeDursun125.

[GPL-3.0-or-later](LICENSE).

