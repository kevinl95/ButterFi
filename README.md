# ButterFi

ButterFi lets students with no home internet read web pages over Amazon
Sidewalk, the free, low-bandwidth network that neighbors' Echo and Ring devices
provide. The student plugs a USB dongle into a Chromebook and types a search or
an address. The dongle sends it through a nearby Echo or Ring to a small AWS
stack, which fetches the page, strips it down to text, and sends that text back.

Each school or family runs ButterFi in its own AWS account with its own dongles.

## Architecture

```mermaid
flowchart LR
    CB["Chromebook<br/>(browser, Web Serial)"]
    DG["ButterFi Dongle"]
    GW["Neighbor's Echo / Ring<br/>(Sidewalk gateway)"]

    subgraph AWS["AWS (us-east-1)"]
        direction TB
        RULE["IoT Core Rule"] --> UP["Uplink Lambda"]
        UP --> SQS["SQS Queue"]
        SQS --> SCR["Scraper Lambda"]
        SCR --> DDB[("DynamoDB<br/>chunks")]
        SCR -->|first chunk| DL["Sidewalk Downlink"]
        DDB --> DWN["Downlink Lambda"]
        DWN -->|resend on chunk request| DL
    end

    CB <-->|Web Serial| DG
    DG <-->|Amazon Sidewalk| GW
    GW -->|uplink| RULE
    DL -.->|downlink| GW
```

1. The student types an address or a search in the
   [student browser](https://kevinl95.github.io/ButterFi/browse.html).
2. The page passes it over USB to the dongle, which sends it over Sidewalk.
3. The Uplink Lambda puts the request on a queue. The Scraper Lambda fetches the
   page (or runs a DuckDuckGo search), converts it to compact text, compresses
   it with Brotli, and stores it in DynamoDB as 236-byte chunks.
4. The scraper sends the first chunk right away. The browser requests the rest a
   few at a time until it has the whole page.

A typical page is 30-50 chunks and takes one to two minutes. The full wire
protocol is in [docs/shared-protocol.md](docs/shared-protocol.md).

## Hardware

Use the **Seeed XIAO nRF52840 Plus** or Plus Sense. The firmware transmits at
+8 dBm, which is within the Plus's FCC grant (Z4T-XIAO52840P, 0.006 W
conducted). The original XIAO nRF52840 won't do, because its grant
(Z4T-XIAONRF52840) only covers about +5 dBm.

The extra power matters because indoor coverage is ButterFi's biggest
limitation. We tested from a house with no Amazon devices of its own. One spot
never connected at 0 dBm and rarely connected at +4 dBm, but connected every
time at +8 dBm.

While the dongle is plugged in, keep it at least 20 cm (8 in) away from people,
for example on the desk or on a USB extension cable. Don't use it in a lap. The
FCC grant requires you to pass this on to whoever uses the dongle.

To print a case, use the
[bottom](enclosure/butterfi_enclosure_bottom.stl) and
[lid](enclosure/butterfi_enclosure_lid.stl). Both print flat without supports,
and two M2 self-tapping screws hold them together. To change the size or fit,
edit [butterfi_enclosure.scad](enclosure/butterfi_enclosure.scad) in OpenSCAD.

## Deploy

### 1. Create the AWS stack

[![Launch Stack](https://s3.amazonaws.com/cloudformation-examples/cloudformation-launch-stack.png)](https://console.aws.amazon.com/cloudformation/home?region=us-east-1#/stacks/create/review?templateURL=https%3A%2F%2Fbutterfi-deploy-us-east-1.s3.us-east-1.amazonaws.com%2Fbutterfi.yaml&stackName=butterfi)

This opens CloudFormation in your AWS account with the current release's
template. Leave the parameters as they are, tick the IAM acknowledgment, and
create the stack. Stay in **us-east-1**, since Sidewalk doesn't work in any
other region. To deploy from the command line, see
[docs/self-hosted-owner-setup.md](docs/self-hosted-owner-setup.md).

| Parameter | Default | Description |
|-----------|---------|-------------|
| `SidewalkDestinationName` | `ButterFiDestination` | Sidewalk destination the devices send to |
| `ChunkTTLHours` | `2` | Hours before stored page text expires (kept short for privacy) |

### 2. Set up the dongles

Each dongle needs its own Sidewalk identity, and you have to create those
separately from the stack. Start by creating one Sidewalk device profile for the
whole school in
[AWS IoT Core](https://us-east-1.console.aws.amazon.com/iot/home?region=us-east-1#/wireless/sidewalk/profiles).

- For one dongle, follow
  [docs/self-hosted-owner-setup.md](docs/self-hosted-owner-setup.md).
- For a classroom, IT staff can run
  [scripts/bulk-provision-aws.py](scripts/bulk-provision-aws.py) as described in
  [docs/xiao-batch-provisioning.md](docs/xiao-batch-provisioning.md).

Then use the
[provisioning page](https://kevinl95.github.io/ButterFi/provision.html) to put
the [release firmware](https://github.com/kevinl95/ButterFi/releases/latest/download/butterfi-xiao-sidewalk.uf2)
and a credential on each dongle. Connect every dongle once near an Echo or Ring
before you send it home with a student.

To remove ButterFi from an AWS account, see
[Uninstall](docs/self-hosted-owner-setup.md#uninstall).

## Browser tools

These pages are hosted on GitHub Pages and need Chrome or Edge. The source and
local development notes are in [web/README.md](web/README.md).

- [Student browser](https://kevinl95.github.io/ButterFi/browse.html) has an
  address bar, clickable links, a back button, a progress bar and Save PDF. On
  shared Chromebooks, **New session** clears the last student's history.
- [Provisioning](https://kevinl95.github.io/ButterFi/provision.html) flashes the
  firmware and loads Sidewalk credentials, for one dongle or a whole batch.
- [Technical console](https://kevinl95.github.io/ButterFi/index.html) shows the
  raw protocol for debugging.

## Blocking and allowing sites

Schools can keep a list of blocked domains, a list of allowed domains, or both.
Blocked domains never load. If there is anything on the allow list, students can
only open those domains and their subdomains. Both lists start empty, so
students can open any site that gets past the filter described below. Search
works even with an allow list, and each result is checked when a student opens
it.

The lists live in the stack's `PolicyTable`. The scraper checks them for every
page and redirect, so changing the browser page or the dongle won't get around
them. If the scraper can't read the table, it uses the last copy it read. If it
has no copy, it doesn't load the page.

ButterFi also looks up every site through
[Cloudflare for Families](https://blog.cloudflare.com/introducing-1-1-1-1-for-families/),
which blocks malware and adult sites. Pages won't load while that service is
unreachable. Students can't enter a bare IP address, because that would skip the
Cloudflare lookup.

Edit the lists with `scripts/manage-policy.py`, which needs `boto3` and AWS
credentials for the school's account. Changes take about a minute to apply.

```bash
scripts/manage-policy.py block add ads.example doubleclick.net   # block these
scripts/manage-policy.py allow add wikipedia.org khanacademy.org # allow only these
scripts/manage-policy.py allow list                              # show the list
scripts/manage-policy.py block remove ads.example                # undo
```

## Privacy

Websites see a request from the school's AWS account, not from the student.
Sidewalk traffic is encrypted, so the neighbor whose Echo or Ring carries it
can't read it. The browser page has no cookies or trackers and forgets its
history when it's closed.

ButterFi's functions never log searches or addresses. A request waits in a queue
until the page has been fetched, and is deleted after 5 minutes if it can't be.
The text of each page expires after `ChunkTTLHours`, and AWS deletes it within a
few days after that. Search result pages usually repeat the search, so that text
can show what a student looked for. Logs are deleted after 7 days.
[PRIVACY.md](PRIVACY.md) has the full statement for schools and families.

## Firmware

You only need to build the firmware if you're changing it. Every
[GitHub Release](https://github.com/kevinl95/ButterFi/releases/latest) includes
`butterfi-xiao-sidewalk.uf2` and its `.sha256`. CI builds both from the tagged
source in Nordic's toolchain container, and you can run the same build yourself:

```bash
podman run --rm -v "$PWD:/work/ButterFi:z" -w /work/ButterFi \
  ghcr.io/nrfconnect/sdk-nrf-toolchain:v3.2.4 -c scripts/ci-build-firmware.sh
```

See [docs/xiao-build.md](docs/xiao-build.md) for developer builds,
[firmware/xiao_nrf52840/README.md](firmware/xiao_nrf52840/README.md) for notes on
the firmware, and
[docs/hardware-validation-checklist.md](docs/hardware-validation-checklist.md)
for the hardware tests to run before a pilot.

## Development checks

Unit tests (the Lambdas are loaded straight from `template.yaml`):

```bash
pip install -r tests/requirements.txt
python -m unittest discover -s tests
node --test tests/web/*.test.mjs
```

Security checks (cfn-lint, checkov, bandit), the same as CI:

```bash
pip install -r scripts/security-requirements.txt
./scripts/security-scan.sh
```

Accepted checkov findings are listed with reasons in [.checkov.yaml](.checkov.yaml).

## Scale and cost

Sidewalk is much slower than the AWS side. ButterFi sends 3 chunks at a time,
because a gateway once refused the dongle until it was restarted after we sent
bigger bursts.

AWS limits each account to 10 downlink messages per second
(`SendDataToWirelessDevice`), and you can ask them to raise it. The downlink
Lambda waits and retries when it hits the limit. If the scraper crashes on a
request, it retries for 5 minutes and then drops the request. Three crashes
within 5 minutes set off a CloudWatch alarm.

For 1,000 students making about 10 requests a day each, we estimate $5-10 a month
in AWS charges: $2-5 for Lambda, $1-3 for DynamoDB and $0.50 for SQS.

## Future work

- Cache popular pages so they aren't fetched again
- Let teachers write their own pages in the ButterFi text format
- Give administrators a usage dashboard with totals only, never one student's
  history
- Update firmware over Sidewalk
