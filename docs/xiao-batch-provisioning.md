# Batch provisioning (a classroom of dongles)

The slow part of a rollout is AWS: one Sidewalk device and one credential per
dongle. [scripts/bulk-provision-aws.py](../scripts/bulk-provision-aws.py) does
that part, then packs everything into one batch file. Whoever flashes the
dongles loads that file once in the provisioning page and plugs in boards one
after another.

## 1. Create the devices and the batch file

Needs the `aws` CLI signed in to the school's account and the
[Sidewalk SDK](https://github.com/nrfconnect/sdk-sidewalk) checkout in
`SIDEWALK_BASE` (its `tools/provision/requirements.txt` installed). It is a dry
run unless you add `--execute`, because creating devices changes your AWS
account.

```bash
curl -LO https://github.com/kevinl95/ButterFi/releases/latest/download/butterfi-xiao-sidewalk.uf2

# Preview:
python3 scripts/bulk-provision-aws.py \
  --device-profile-id <your-sidewalk-device-profile-id> \
  --count 30 --name-prefix ROOM-204 \
  --batch-id room-204-spring-2026

# Create the devices and the batch file:
python3 scripts/bulk-provision-aws.py \
  --device-profile-id <your-sidewalk-device-profile-id> \
  --count 30 --name-prefix ROOM-204 \
  --batch-id room-204-spring-2026 \
  --uf2 butterfi-xiao-sidewalk.uf2 \
  --execute
```

Use `--names-file` (one `device_id[,device_name]` per line) for your own IDs.
Device names end up in AWS, so don't put students' names in them (see
[PRIVACY.md](../PRIVACY.md)).

Output goes to `provisioning/<batch-id>/`, which is gitignored and readable
only by you because it holds the devices' private keys:

- `credentials/<device_id>.hex`: each device's credential
- `<batch-id>-manifest.csv`: `device_id`, `device_name`, `credential_path`
- `<batch-id>.json`: the batch file (with `--uf2`)

A failed run is safe to repeat. Devices that already have a credential are
skipped, and a device that was created in AWS before a later step failed is
reused, not created twice.

Always use the release UF2 from GitHub, never a local debug build: debug builds
can add a second USB port or print the device's Bluetooth identity key.

## 2. Flash the dongles

Open the [provisioning page](https://kevinl95.github.io/ButterFi/provision.html)
in Chrome or Edge and load the batch file. For each board the page:

1. picks the next device not yet done and shows its label;
2. writes the batch's UF2 to the board's bootloader drive;
3. after the reboot, writes that device's credential over USB (frame `0x07`),
   which reboots the board again;
4. reconnects, confirms the firmware is running, and marks the device done.

Before handing the dongles out, connect each one once near an Echo or Ring with
Sidewalk turned on and load a page. The page marks a dongle done when its
firmware runs, not when it has registered with Sidewalk.

Progress is kept in this browser's local storage, keyed by `batch_id`, so
finish a batch on the same computer and browser. **Reset Batch Progress** on the
page starts over.

## Batch file format

`format` must be `butterfi-batch-v1`. `batch_id` and `devices` are required;
`label` and `firmware` are optional.

```json
{
  "format": "butterfi-batch-v1",
  "batch_id": "room-204-spring-2026",
  "label": "Room 204 · Spring 2026",
  "firmware": {
    "file_name": "butterfi-xiao-sidewalk.uf2",
    "format": "uf2",
    "content_base64": "<base64 UF2>"
  },
  "devices": [
    {
      "device_id": "ROOM-204-001",
      "device_name": "ROOM-204 / 001",
      "credential": {
        "file_name": "ROOM-204-001.hex",
        "format": "hex",
        "content_base64": "<base64 of the .hex file text>"
      }
    }
  ]
}
```

A credential's `format` is `json` (the AWS `certificate.json`), `hex` (Intel HEX
text) or `bin` (the raw bytes for `mfg_storage`). `device_name` is only a label
for the page and its flash log; nothing is stored on the device.

To build a batch file from credentials you made another way, list them in a CSV
with `device_id`, `device_name` and `credential_path` columns, then:

```bash
python3 scripts/build-batch-package.py \
  --uf2 butterfi-xiao-sidewalk.uf2 \
  --manifest provisioning/room-204.csv \
  --output provisioning/room-204-batch.json \
  --batch-id room-204-spring-2026 \
  --label "Room 204 · Spring 2026"
```
