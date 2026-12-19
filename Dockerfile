# Reproducible build in a container. See BUILD.md.
#
#   docker build --build-arg TARGET=f1 --target artifacts -o out .
#
# TARGET (default f1):
#   f1       RF Toolbox v0.4.0-RC4 for the original NanoVNA-F v1 (STM32F103VE). Runs the
#            integrity check and native tests; size/stack limits are enforced by the Makefile.
#   v2       DipStick for NanoVNA-F V2 Rev.D (Artery AT32F403A)          [not RF Toolbox]
#   v2-revc  DipStick for NanoVNA-F V2 Rev.C (GigaDevice Cortex-M3)      [not RF Toolbox]
#   v3       DipStick for NanoVNA-F V3 (Artery AT32F403A), EXPERIMENTAL  [not RF Toolbox]
#   v3-s21   v3 plus the RF Toolbox S21 screens, EXPERIMENTAL, port 2 switching unmeasured
#
# Only f1 is validated for this release. Debian 13 (trixie) ships arm-none-eabi GCC 14.x,
# matching the toolchain the F1 size/stack limits were validated with.
FROM debian:trixie-slim AS build

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential gcc-arm-none-eabi binutils-arm-none-eabi \
      libnewlib-arm-none-eabi python3 ca-certificates \
 && rm -rf /var/lib/apt/lists/*

ARG TARGET=f1
WORKDIR /src
COPY . /src

# Every target leaves its flashable image as /out/update.bin (the name the bootloaders expect).
RUN set -eux; mkdir -p /out; \
    sha256sum -c verification/publication-files.sha256; \
    case "$TARGET" in \
      f1) \
        make -C NANOVNA_F clean; \
        make -C NANOVNA_F test-fonts test-tdr test-filter test-s21 test-usb test-navigation; \
        make -C NANOVNA_F prepare-update; \
        arm-none-eabi-size NANOVNA_F/build/NanoVNA-F_DipStick-V0.4.0-RC4.elf; \
        stat -c '%s bytes' NANOVNA_F/build/flash-rc4/update.bin; \
        (cd NANOVNA_F/build/flash-rc4 && sha256sum -c SHA256SUMS.txt); \
        cp NANOVNA_F/build/flash-rc4/* NANOVNA_F/build/NanoVNA-F_DipStick-V0.4.0-RC4.elf /out/ ;; \
      v2)      make -C NANOVNA_F_V2 clean all ;; \
      v2-revc) make -C NANOVNA_F_V2 clean all REVC=1 ;; \
      v3)      make -C NANOVNA_F_V2 clean all V3=1 ;; \
      v3-s21)  make -C NANOVNA_F_V2 clean all V3=1 S21=1 ;; \
      *) echo "Unknown TARGET '$TARGET' (use f1, v2, v2-revc, v3 or v3-s21)" >&2; exit 1 ;; \
    esac; \
    if [ "$TARGET" != f1 ]; then \
      bin=$(ls NANOVNA_F_V2/build/*.bin); \
      cp "$bin" /out/; cp "$bin" /out/update.bin; \
      cp NANOVNA_F_V2/build/*.elf /out/; \
      stat -c '%s bytes: %n' "$bin"; \
      (cd /out && sha256sum update.bin | tee SHA256SUMS.txt); \
    fi

# Export just the artifacts: docker build --target artifacts -o out .
FROM scratch AS artifacts
COPY --from=build /out/ /
