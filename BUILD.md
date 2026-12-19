# Build and installation — RF Toolbox v0.4.0-RC4

This release candidate targets only the first-generation NanoVNA-F (STM32F103VE). Do not use a root-level H/H4 build or the F V2 build. Preserve the original bootloader, existing calibration areas and a known-good backup image. Do not perform a mass erase, change option bytes or use `update.all`.

## Ubuntu / WSL

```sh
sudo apt update
sudo apt install build-essential gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi python3
```

From the repository root:

```sh
sha256sum -c verification/publication-files.sha256
make -C NANOVNA_F clean
make -C NANOVNA_F test-fonts test-tdr test-filter test-s21 test-usb test-navigation
make -C NANOVNA_F prepare-update
```

Output: `NANOVNA_F/build/flash-rc4/update.bin`. The firmware identifies itself on the instrument as `RF Toolbox V0.4.0-RC4`.

```sh
arm-none-eabi-size NANOVNA_F/build/NanoVNA-F_DipStick-V0.4.0-RC4.elf
stat -c '%s bytes' NANOVNA_F/build/flash-rc4/update.bin
arm-none-eabi-nm -n NANOVNA_F/build/NanoVNA-F_DipStick-V0.4.0-RC4.elf | grep -E ' (_ebss|_estack)$'
(cd NANOVNA_F/build/flash-rc4 && sha256sum -c SHA256SUMS.txt)
```

The public hardware-tested RC3 reference image was 163148 bytes, with 692 bytes free. UX1 repacks the big font losslessly and passed the maintainer hardware tests (157996-byte BIN). UX3 (159604-byte BIN, 4236 bytes free, 6912 bytes stack space) passed the maintainer hardware checklist. RC4 retains the UX3 functional source; the exact RC4 image requires a fresh build and physical checklist, recorded in verification/rc04/final-image.md. Use default APP_OPT=-Os and GFX_OPT=-Oz as in exp3 (GCC 14.2.1). The original bootloader limit is 163840 bytes (160 KiB); the linker requires at least 6144 bytes between static data and stack top. Toolchain versions can change output size. Never relax these checks to fit a build. The remaining space is reserved for fixes.

Install only the verified `update.bin` using the original NanoVNA-F update-drive procedure documented in [NANOVNA_F/README.md](NANOVNA_F/README.md), if applicable to your hardware; preserve a known-good firmware and use stable power. Consult the original hardware instructions before entering update mode. Use only a verified RC4 release image or a locally built and tested RC4 image. Keep the released RC3 image for rollback. Use the exact verified image.

## Docker

To build without installing the toolchain on the host, use the `Dockerfile` in the repository root. It is based on Debian 13 (trixie), runs the same integrity check, native tests and `prepare-update` steps as above, and fails if any step or size/stack check fails.

```sh
docker build -t rftoolbox-build .
docker build --target artifacts -o out .
```

To build another target, pass `--build-arg TARGET=<name>`. The default is `f1`, the only target validated for this release.

| TARGET | Firmware | Status |
|---|---|---|
| `f1` | RF Toolbox v0.4.0-RC4, original NanoVNA-F v1 (STM32F103VE) | Validated for RC4 |
| `v2` | DipStick, NanoVNA-F V2 Rev.D (Artery AT32F403A) | Inherited, outside RC4 validation |
| `v2-revc` | DipStick, NanoVNA-F V2 Rev.C | Inherited, outside RC4 validation |
| `v3` | DipStick, NanoVNA-F V3 (Artery AT32F403A) | Experimental, outside RC4 validation |
| `v3-s21` | `v3` plus the RF Toolbox transmission (S21) screens | Experimental. The port 2 switch setting is taken from the stock firmware and has not been measured. |

```sh
docker build --build-arg TARGET=v3 --target artifacts -o out .
```

The non-`f1` targets are DipStick, not RF Toolbox (no Antenna Check, no TDR Analyzer), and do not run the F1 tests or size checks. Do not flash an image onto hardware other than the one it was built for.

The `--target artifacts -o out` commands export the artifacts to `out/` in the directory where you ran them (the repository root). For `f1`: `out/update.bin` (the image to install), `out/SHA256SUMS.txt` and `out/NanoVNA-F_DipStick-V0.4.0-RC4.elf`. The other targets give `out/update.bin`, a copy under its original name, the `.elf` and `SHA256SUMS.txt`. Verify with `(cd out && sha256sum -c SHA256SUMS.txt)`. Compare the reported sizes with the figures above; a different toolchain version can change the output size.

## Source layout

The repository is a fork of the upstream DipStick firmware, which supports several NanoVNA models. Only two of the `NANOVNA_*` directories matter for RF Toolbox. The directory names are historical and do not describe their contents accurately.

| Directory | Contents | RF Toolbox? |
|---|---|---|
| `NANOVNA_F` | RF Toolbox for the original NanoVNA-F v1 (STM32F103VE): S21, Filter Check, TDR, USB PC Link and the F1 drivers (`rf_f1.c`, `si5351_f.c`, `aic3204_f.c`). **Build here.** | Yes |
| `NANOVNA_F_V2` | Despite its name, the shared F-series DipStick framework: `dipstick.c`, `hw.c`, `startup.c`, `rf.h`, `hw.h`. The F1 build compiles these files with `-DDT_F1_*` flags. It also holds the V2 (Rev.D, Rev.C) and V3 hardware code (`rf.c`, `rf_v3.c`, `link*.ld`). It was the first F-series port and later targets were added to it instead of a new directory. | Yes, as the base |
| `NANOVNA_STM32_F072` | ChibiOS board files for the 2.8" NanoVNA-H | No |
| `NANOVNA_STM32_F303` | ChibiOS board files for the NanoVNA-H4 | No |

`vna_modules/` holds screens and graphics shared by the F-series builds. The `.c` and `.h` files at the repository root are the inherited NanoVNA-D code for the H and H4 (built by the root `Makefile` with `TARGET=F072` or `TARGET=F303`). Do not use them for this release.

## Source integrity

`verification/publication-files.sha256` lists all files in the publication snapshot except itself. The native regression tests validate the F1 target; the inherited upstream CI does not establish compatibility with other targets.
