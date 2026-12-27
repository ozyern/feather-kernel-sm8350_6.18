<p align="center">
  <img src="feather/art/banner.svg" alt="Feather Kernel, Linux 6.18 for the OnePlus 9 Pro" width="100%">
</p>

# Feather Kernel SM8350 (Lahaina) Linux 6.18 💋

**Light on its feet, short n' sweet.** Android Common Kernel `6.18.70`
(`android17-6.18`) for the OnePlus 9 Pro (Snapdragon 888), with mainline-first
SoC drivers, Rust, BakaSU root and SELinux support. Named like the song, built
to feel like one.

> [!WARNING]
> **Still in rehearsal, not for daily use.** The phone can freeze or restart
> when it goes to sleep, most often with Wi-Fi on. Please, please, please keep a
> backup of your `boot` partition, and use the
> [5.4 kernel](https://github.com/ozyern/feather-kernel-sm8350) until this
> notice is gone.

*Unofficial fan project, inspired by Sabrina Carpenter. Not affiliated with or
endorsed by her, OnePlus or Qualcomm.*

## 🎀 The Tour Crew (Architecture)

One `Image` carries everything and keeps the stock bootloader and the ColorOS
vendor partition happy:

1. **The headliner: core kernel** (`arch/`, `drivers/`, `fs/`, `net/`, `sound/`):
   mainline SM8350 clocks, interconnects, DRM/DPU display and `ath11k` Wi-Fi,
   next to the KGSL GPU driver and the bridges Android's vendor services expect.
2. **The costume change: embedded device trees**
   (`arch/arm64/kernel/sm8350-dtb-table.inc`): the bootloader hands over the
   stock 5.4 device tree, and the kernel swaps in the 6.18 one for the board it
   finds itself on.
3. **The setlist: board files** (`arch/arm64/boot/dts/qcom/`):
   - `sm8350-oneplus-martini.dts`: the shared base, from the OnePlus 9RT.
   - `sm8350-oneplus-lemonadep.dts`: what is different on the OnePlus 9 Pro.
   - `sm8350-oneplus-lemonadep-camera.dtsi` and `-sensors.dtsi`: its cameras and sensors.
4. **Backing vocals: vendor drivers** (`techpack/camera`, `techpack/video`):
   the camera and hardware video drivers the stock apps talk to, built in.
5. **Backstage: `feather/`**: the build script, the AnyKernel3 package and the
   boot image repacker. Options live in `arch/arm64/configs/feather_618.fragment`.

## 💌 On the Guest List (Supported Devices)

| Device | Codename | Project ID | Device tree | Status |
|---|---|---|---|---|
| OnePlus 9 Pro | `lemonadep` | `19815` | `sm8350-oneplus-lemonadep.dts` | In testing on BrinaOS 17.0.2.302 |
| OnePlus 9RT | `martini` | `20820` | `sm8350-oneplus-martini.dts` | Built in, not tested here |

The OnePlus 9 (`lemonade`) is not on the list yet: it has no 6.18 device tree.

## ☕ The Setlist (Subsystem Status)

| Track | Status | Notes |
|---|---|---|
| Boot and storage | 💖 Works | Embedded device trees, encrypted UFS storage |
| Display | 💖 Works | AMB670YF01 panel at 1440x3216, up to 120 Hz |
| Touch | 💖 Works | Synaptics S3908 |
| Haptics | 💖 Works | AW8697, including O-Haptics |
| USB and adb | 💖 Works | |
| Wi-Fi | 🎤 In rehearsal | Works while awake, tied to the sleep freeze |
| Sleep | 💔 Not yet | Can freeze or restart, and does not reach the deepest state |
| Audio, cameras, video, sensors | 🎤 In rehearsal | Drivers in place, need more testing |
| Calls, mobile data, GPS | 🤍 Not tested | |
| Fingerprint | 🤍 Not tested | Our test phone has a third-party display |

💖 works on the test phone · 🎤 needs more testing · 🤍 not tested · 💔 broken

## 💄 Short n' Sweet (Quick Start)

You need LLVM/Clang (built with 21.1.8 here), Rust with its sources, `bindgen`,
`dtc`, `cpp` and Python 3.

```bash
# KernelSU comes as a submodule
git clone --recursive https://github.com/ozyern/feather-kernel-sm8350_6.18.git
cd feather-kernel-sm8350_6.18

# Build the Image with every board device tree inside
FEATHER_OUT=../out feather/build.sh

# Wrap it as an AnyKernel3 zip
FEATHER_OUT=../out FEATHER_DIST=../dist feather/package.sh

# Or also make a boot.img from your own stock one
FEATHER_OUT=../out FEATHER_DIST=../dist feather/package.sh /path/to/stock-boot.img
```

**Try it before you commit.** With an unlocked bootloader, this starts the kernel
once and leaves the installed one alone:

```bash
fastboot boot ../dist/<name>_boot.img
```

## 🫶 Please Please Please (Reporting Bugs)

Open an issue with your device, ROM version, whether the display is original,
what you did and what happened. If the phone restarted by itself, say whether it
was asleep and whether Wi-Fi was on.

## 🪶 Liner Notes (Credits)

| Project | Source | What it gave us |
|---|---|---|
| **Android Common Kernel** | [android.googlesource.com/kernel/common](https://android.googlesource.com/kernel/common) | The Linux 6.18 base |
| **OnePlus 9RT (`martini`) 6.18** by one899 | [kernel](https://github.com/one899/android_kernel_oneplus_martini) · [modules and device tree](https://github.com/one899/android_kernel_modules_and_devicetree_oneplus_martini) | The SM8350 port this kernel is built on |
| **SM8250 6.18 unified kernel** by toraidl | [android_kernel_oneplus_sm8250_6.18](https://github.com/toraidl/android_kernel_oneplus_sm8250_6.18) | The layout of this README |
| **BakaSU / KernelSU** | [BakaSU](https://github.com/Baka-SU/BakaSU) · [KernelSU](https://github.com/tiann/KernelSU) | Root |
| **AnyKernel3** by osm0sis | [AnyKernel3](https://github.com/osm0sis/AnyKernel3) | The flashable zip |
| **OnePlus / OPLUS and Qualcomm** | GPL source releases | Vendor drivers for camera, video, haptics and more |
| **Sabrina Carpenter** | | The mood, the name and the pink |

Licensed under GPL-2.0, like the Linux kernel. See `COPYING`.

<p align="center"><i>made with espresso by <a href="https://github.com/ozyern">@ozyern</a> 💋</i></p>
