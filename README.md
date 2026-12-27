<img src="feather/art/banner.svg" alt="Feather, Linux 6.18 for the OnePlus 9 Pro" width="100%">

# Feather Kernel SM8350, Linux 6.18

*Named after the Sabrina Carpenter song, and trying to live up to it.*

Feather moves the OnePlus 9 Pro from the Linux 5.4 it shipped with to Android
Common Kernel `6.18.70`. The bootloader, vendor partition and ROM stay as they are.
Root comes from BakaSU.

> [!NOTE]
> Early release with two known bugs, both in standby: it uses more battery than
> 5.4, and Wi-Fi can drop. Details are in [Known bugs](#known-bugs). If you need a
> phone you can rely on today, use the
> [5.4 kernel](https://github.com/ozyern/feather-kernel-sm8350).

## For Sabrina

This kernel is named after a song. **"Feather"**, from
**Sabrina Carpenter**'s *emails i can't send fwd:*, is about how light you feel
once you let go of what was weighing you down. That is a good brief for a pop
song and a better one for a kernel, so it became the name and then the rule: if
something slows the phone down and nobody would miss it, it goes.

The colours, the section names and the general attitude are hers too. If you
only take one thing from this page, make it the music:

- [*emails i can't send fwd:*](https://en.wikipedia.org/wiki/Emails_I_Can%27t_Send), the home of "Feather"
- [*Short n' Sweet*](https://en.wikipedia.org/wiki/Short_n%27_Sweet), whose name is on the build section below
- [sabrinacarpenter.com](https://www.sabrinacarpenter.com), for everything else

Feather is a fan project. Sabrina Carpenter and her team have nothing to do with
it and do not endorse it.

## Tracklist

What runs today, checked on one OnePlus 9 Pro with BrinaOS 17.0.2.302.

| | | |
|---:|---|---|
| 1 | **Boot and storage** | Works, with encryption |
| 2 | **Display** | Works, 1440x3216 at up to 120 Hz |
| 3 | **Touch** | Works |
| 4 | **Haptics** | Works, O-Haptics included |
| 5 | **USB and adb** | Works |
| 6 | **Wi-Fi** | Works |
| 7 | **Audio, cameras, video, sensors** | Drivers in place, more testing needed |
| 8 | **Calls, mobile data, GPS** | Work, confirmed by a tester |
| 9 | **Fingerprint** | Driver in place, unlocking not confirmed yet. Needs the original display |
| 10 | **Sleep** | Sleeps and wakes, but does not reach deep sleep yet |
| 11 | **Low battery protection** | In place, not tested on an empty battery |
| 12 | **Custom charging limit** | Works with the ColorOS setting |

## Known bugs

- **Standby uses more battery than on 5.4.** The processor sleeps, but the chip
  does not reach its deepest sleep state.
- **Wi-Fi can disconnect in standby.** It reconnects shortly after the phone wakes
  up. Until then, messages that arrive over Wi-Fi can be late.

Root needs the BakaSU app v1.0.0 or newer. Older versions of the app do not get
root on this kernel.

## Devices

| Device | Codename | Project | |
|---|---|---|---|
| OnePlus 9 Pro | `lemonadep` | `19815` | In testing |
| OnePlus 9RT | `martini` | `20820` | Builds, not tested here |

The OnePlus 9 (`lemonade`) has no 6.18 device tree yet.

## Behind the scenes

The bootloader still hands over the stock 5.4 device tree. Early in boot, Feather
reads which board it is on and switches to its own 6.18 device tree, all of which
are built into one `Image`.

| Path | What lives there |
|---|---|
| `arch/arm64/boot/dts/qcom/sm8350-oneplus-*` | Device trees; `martini` is the shared base, `lemonadep` the 9 Pro on top |
| `arch/arm64/configs/feather_618.fragment` | Every option Feather changes, with the reason |
| `techpack/` | The camera and video drivers the stock apps expect |
| `feather/` | Build, AnyKernel3 and boot image scripts |

## Short n' Sweet: building it

You need Clang and LLVM (21.1.8 is what we use), Rust with its sources, `bindgen`,
`dtc`, `cpp` and Python 3.

```bash
git clone --recursive https://github.com/ozyern/feather-kernel-sm8350_6.18.git
cd feather-kernel-sm8350_6.18
export FEATHER_OUT=../out FEATHER_DIST=../dist

feather/build.sh                              # the Image
feather/package.sh /path/to/stock-boot.img    # flashable zip and boot.img
```

Try it without installing it. This starts Feather once, and the next restart
brings your current kernel back:

```bash
fastboot boot ../dist/<name>_boot.img
```

Keep a copy of your own `boot` partition before you flash anything.

## Please Please Please: report bugs well

Tell us the device, the ROM version, whether the display is original, and what
happened. If the phone restarted by itself, add whether it was asleep and whether
Wi-Fi was on.

## Liner notes

**Inspiration:** Sabrina Carpenter, for "Feather" and everything around it.

**Built on**

- [Android Common Kernel](https://android.googlesource.com/kernel/common) 6.18
- [OnePlus 9RT 6.18 kernel](https://github.com/one899/android_kernel_oneplus_martini)
  and [its modules and device tree](https://github.com/one899/android_kernel_modules_and_devicetree_oneplus_martini)
  by one899, the SM8350 port Feather started from
- [BakaSU](https://github.com/Baka-SU/BakaSU) and [KernelSU](https://github.com/tiann/KernelSU) for root
- [AnyKernel3](https://github.com/osm0sis/AnyKernel3) by osm0sis for the installer
- The GPL sources of OnePlus, OPLUS and Qualcomm
- [SM8250 6.18 kernel](https://github.com/toraidl/android_kernel_oneplus_sm8250_6.18)
  by toraidl, whose README this one is modelled on

**Written by** [@ozyern](https://github.com/ozyern). Licensed under GPL-2.0, see `COPYING`.
