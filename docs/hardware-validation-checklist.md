# Hardware validation checklist

Run this on a new board, a new SDK version, or before a pilot. Each step tests
one layer, so a failure points at that layer. Don't move on until a step
passes. The full round trip has passed on hardware, most recently on the first
XIAO nRF52840 Plus (2026-11-24).

## 1. USB only (no Sidewalk)

Build the USB-control profile, which skips Sidewalk start-up:

```bash
BUTTERFI_USB_CONTROL_DEBUG=ON BUTTERFI_INCLUDE_SIDEWALK=OFF ./scripts/build-xiao.sh rebuild
```

Copy `firmware/xiao_nrf52840/build/xiao_nrf52840/zephyr/zephyr.uf2` to the
board's `XIAO-BOOT` drive (double-tap reset), then:

```bash
python3 scripts/probe-butterfi-status.py --tty /dev/ttyACM0
```

Expect a decoded `device_status` frame and no checksum errors. A failure here
is in USB framing or the build, not Sidewalk or AWS.

## 2. Provisioning page

Follow steps 3-4 of [self-hosted-owner-setup.md](./self-hosted-owner-setup.md)
with the release UF2 and a real credential. Select the bootloader drive fresh
each time (a handle from an earlier bootloader session goes stale). A write
error during the UF2 copy is expected: the bootloader reboots as soon as it has
the image.

Expect the page to write the credential, reconnect after the reboot, and report
"ButterFi firmware is running".

## 3. Stack and device

Deploy the stack and create the Sidewalk device per
[self-hosted-owner-setup.md](./self-hosted-owner-setup.md), in **us-east-1**.
Other regions answer general IoT Wireless calls but refuse Sidewalk device
profiles and devices (`AccessDeniedException`).

## 4. Sidewalk registration

Put the dongle near a Sidewalk gateway (an Echo or Ring with Sidewalk on in the
Alexa app: More → Settings → Account Settings → Amazon Sidewalk). No pairing
step is needed. Watch with:

```bash
python3 scripts/probe-butterfi-status.py --tty /dev/ttyACM0
```

Expect `Sidewalk ready` and `link=BLE` within a minute next to a gateway. AWS
then shows the device as `RegisteredReachable`. At the edge of range it can take
much longer and the link drops and returns; watch for a while before calling it
stuck.

To see why a link drops, flash the field-debug profile
(`"prj.sidewalk.conf;prj.sidewalk-log.conf"`, see [xiao-build.md](./xiao-build.md))
and read the log on `/dev/ttyACM1`.

## 5. Load a page

In the [student browser](https://kevinl95.github.io/ButterFi/browse.html), load
a short search first, then a long article (30+ chunks), which exercises the
resend path. Follow it in CloudWatch: the Uplink Lambda logs `type=0x01`, the
Scraper logs the chunk count, and the Downlink Lambda logs each resend batch.
Expect the page to render once every chunk has arrived.

## 6. Interrupted transfer

Unplug the dongle in the middle of a long page and plug it back in. Expect the
browser to show "Resuming…" and finish the page without a new query.

## 7. Content filter

Fetch a handful of sites the class will actually use and check that Cloudflare
for Families blocks none of them. A wrongly blocked site is a Cloudflare policy
question, not a ButterFi bug.

You can't test the scraper's fetches from most laptops: many networks block
outbound DNS to public resolvers, so every fetch fails with "the safety filter
could not be reached". That is the fail-closed path working; test in Lambda.

## 8. Release build

Flash the release UF2 before the dongle goes to anyone. Debug builds add a
second USB port and can print the Bluetooth identity key.

## Lessons from bring-up

These cost days to find. The settings themselves are explained in comments in
`firmware/xiao_nrf52840/prj.sidewalk.conf`.

- **Test crypto changes on a fresh board.** The Sidewalk keys are imported into
  secure storage once, on a board's first boot with a credential. A change that
  breaks the import (missing SHA-512, an mbedTLS heap below 1024) or the first
  registration (`MBEDTLS_PSA_STATIC_KEY_SLOTS` off) won't show on a board that
  has already registered.
- **The UF2 bootloader can't write `mfg_storage`.** It ignores blocks outside
  the app area, which is why the credential goes over USB after boot.
- **Sidewalk write-protects `mfg_storage` once it starts.** Erasing it after
  that faults the CPU, which now restarts the board. The
  firmware saves a USB-sent credential and writes it early in the next boot.
- **Some settings fault this board at boot:** turning the console or log off,
  `CONFIG_BT_SETTINGS=y`, an mbedTLS heap of 4096 or more.
- **Every downlink needs a fresh Sidewalk sequence number.** The device silently
  drops a repeat of any of its ~10 most recent; the stack keeps a counter per
  device.
- **Stack overflows fail silently** (dark LED, no log). Build with
  `CONFIG_THREAD_ANALYZER=y` when changing anything on a thread's stack.
- **The USB diagnostic LED colors latch** until the next event. Confirm state
  with the probe script.
