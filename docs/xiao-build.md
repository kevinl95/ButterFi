# Building the firmware

Owners don't need this: flash the release UF2 from
[GitHub Releases](https://github.com/kevinl95/ButterFi/releases/latest). This
page is for changing the firmware.

## Exact reproduction (recommended)

CI builds releases with [scripts/ci-build-firmware.sh](../scripts/ci-build-firmware.sh)
inside Nordic's pinned toolchain image. It fetches the exact SDK revisions,
builds the student profile, refuses to finish if a debug setting slipped in,
and writes `dist/butterfi-xiao-sidewalk.uf2` plus its `.sha256`:

```bash
podman run --rm -v "$PWD:/work/ButterFi:z" -w /work/ButterFi \
  ghcr.io/nrfconnect/sdk-nrf-toolchain:v3.2.4 -c scripts/ci-build-firmware.sh
```

(`docker run` works the same.) The first run downloads a few GB of SDK into
`../ncs`.

## Local SDK build

The firmware is validated on **nRF Connect SDK v3.2.4** with
**sdk-sidewalk** at commit `557c920df3207604a520f76850fa8e997f76544d`
(an add-on, not part of the NCS manifest). Other versions may build but are
untested: crypto and registration problems only show up on a fresh board (see
the mbedTLS heap note in `prj.sidewalk.conf`).

1. Install NCS v3.2.4 with Nordic's
   [install guide](https://docs.nordicsemi.com/bundle/ncs-latest/page/nrf/installation/install_ncs.html).
2. Clone [sdk-sidewalk](https://github.com/nrfconnect/sdk-sidewalk), check out
   the commit above, and make it visible beside `zephyr/` (the build helper
   requires this):

   ```bash
   export NCS_ENV_JSON=~/ncs/toolchains/<toolchain-id>/environment.json  # find ~/ncs/toolchains -name environment.json
   export ZEPHYR_BASE=~/ncs/v3.2.4/zephyr
   export SIDEWALK_BASE=~/sdk-sidewalk
   ln -sfn "$SIDEWALK_BASE" "$(dirname "$ZEPHYR_BASE")/sidewalk"
   ```

   `NCS_ENV_JSON` isn't needed inside a Toolchain Manager shell.

3. Build from the repo root with [scripts/build-xiao.sh](../scripts/build-xiao.sh):

   ```bash
   BUTTERFI_INCLUDE_SIDEWALK=ON \
   BUTTERFI_USB_CONTROL_DEBUG=OFF \
   BUTTERFI_EXTRA_CONF_FILE=prj.sidewalk.conf \
   ./scripts/build-xiao.sh rebuild
   ```

   Use `rebuild` whenever you change these variables. `build` reuses the
   previous configuration and silently ignores them.

The UF2 lands in `firmware/xiao_nrf52840/build/xiao_nrf52840/zephyr/zephyr.uf2`.
Double-tap reset and copy it to the `XIAO-BOOT` drive, or use the provisioning
page. Set `BUTTERFI_BUILD_DIR` to build elsewhere.

## Profiles

| `BUTTERFI_EXTRA_CONF_FILE` | Use |
|----------------------------|-----|
| `prj.sidewalk.conf` | Student release: one USB port, log on the `uart0` pins |
| `"prj.sidewalk.conf;prj.sidewalk-log.conf"` | Field debug: the Sidewalk log on a second USB port (`/dev/ttyACM1`) |
| `prj.sidewalk-debug.conf` (with `BUTTERFI_USB_CONTROL_DEBUG=ON`) | USB protocol testing; Sidewalk start-up is skipped |

The debug profiles add a second port to the browser's device picker or skip
Sidewalk, and one-off debug options such as `CONFIG_BT_LOG_SNIFFER_INFO` print
the Bluetooth identity key. Reflash the release build before a dongle goes to
anyone.

The board is touchy about some settings. These faulted it at boot in testing,
so don't use them without a debug probe: turning the console or log off
completely, `CONFIG_BT_SETTINGS=y`, and an mbedTLS heap above 1024.

## If the build fails

1. `ZEPHYR_BASE` and `SIDEWALK_BASE` point at real trees.
2. `$(dirname "$ZEPHYR_BASE")/sidewalk` exists (the symlink above).
3. `NCS_ENV_JSON` points at a real `environment.json` (outside Toolchain Manager).
4. You ran the helper from the repo root, with `rebuild`.
