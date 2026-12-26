# ButterFi firmware (XIAO nRF52840 Plus)

Zephyr/nRF Connect SDK firmware for the dongle. It runs a BLE-only Amazon
Sidewalk stack and a USB serial port that the browser pages talk to. It
transmits at +8 dBm, which only the Plus's FCC grant covers; see
[Hardware](../../README.md#hardware) before running it on any other board.

The SDK has no Plus board definition; the Plus uses the same chip and builds as
`xiao_ble`. Build instructions: [docs/xiao-build.md](../../docs/xiao-build.md).

## What it does

- Relays the browser's queries (Sidewalk uplink `0x01`) and chunk requests
  (`0x02`), and forwards each `0x81` response chunk to the browser untouched.
- Accepts the Sidewalk credential over USB (frame `0x07`) and writes it to the
  `mfg_storage` flash area, which the UF2 bootloader can't write.
- Reports status over USB and on the RGB LED.

The USB port speaks the binary frame protocol in
[docs/shared-protocol.md](../../docs/shared-protocol.md), not text commands.

## One USB port on student builds

The release profile (`prj.sidewalk.conf`) exposes a single USB serial port, so a
student's device picker shows exactly one choice. The Zephyr console and log stay
enabled (turning them off faults this board at boot) but go to the hardware
`uart0` pins, readable with a USB-UART adapter. The field-debug profile
(`prj.sidewalk-log.conf` on top) moves the log to a second USB port instead.

The settings in `prj.sidewalk.conf` carry comments explaining each one,
including the two that registration depends on (SHA-512 and the 1024-byte
mbedTLS heap).

## Checking a board

```bash
./scripts/probe-butterfi-status.py --tty /dev/ttyACM0
```

This sends a status request and decodes the reply (device state, link, active
request). Don't trust the LED alone: the USB diagnostic colors can stay latched
from an old, harmless event.

## LED

| Color  | Pattern    | Meaning |
|--------|------------|---------|
| Blue   | Slow pulse | Booting |
| Red    | Slow blink | Not registered with Sidewalk (no credential yet, or registration pending) |
| Yellow | Fast blink | Connecting to Sidewalk |
| Green  | Solid      | Connected, ready |
| White  | Flash      | Transmitting |
| Red    | Fast blink | Error |

## Files

```
src/main.c            Sidewalk start-up and events, USB request handling, LED thread
src/butterfi_usb.c/h  USB serial transport and frame parser
src/butterfi_config.c/h  ButterFi's small NVS store (one-time maintenance marker)
pm_static.yml         Flash partitions (mfg_storage at 0xEB000)
app.overlay           USB serial ports; log-cdc.overlay adds the debug port
prj*.conf             Build profiles (see docs/xiao-build.md)
```
