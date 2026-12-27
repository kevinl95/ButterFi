# ButterFi

ButterFi lets a student with no home internet read web pages over Amazon
Sidewalk, the free, low-bandwidth network carried by neighbors' Echo and Ring
devices. A
USB dongle plugged into a Chromebook sends the student's query through a nearby
gateway to a small AWS stack. The stack fetches the page, turns it into compact
text, and sends it back in pieces. Nothing is generated: students read the
page's own text.

Each school (or family) runs its own copy: their own AWS account, their own
dongles. There is no shared ButterFi server.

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
2. The page sends it over USB to the dongle, which sends it over Sidewalk.
3. The Uplink Lambda queues it; the Scraper Lambda fetches the page (or a
   DuckDuckGo search), converts it to compact text, compresses it with Brotli,
   and splits it into 236-byte chunks stored in DynamoDB.
4. The scraper sends chunk 0 at once. The browser asks for the rest, a few at a
   time, until it has the whole page.

A typical page is 30-50 chunks and takes one to two minutes. The full wire
protocol is in [docs/shared-protocol.md](docs/shared-protocol.md).

## Hardware

Use the **Seeed XIAO nRF52840 Plus** (or Plus Sense). The firmware transmits at
+8 dBm, which the Plus's FCC grant (Z4T-XIAO52840P, 0.006 W conducted) covers.
In-home coverage is ButterFi's main limit: from a house with no Amazon devices,
a spot that never connected at 0 dBm and rarely at +4 dBm connected every time
at +8 dBm. Don't use the original XIAO nRF52840; its grant (Z4T-XIAONRF52840)
covers only about +5 dBm.

The Plus's grant requires telling end users how to limit RF exposure: keep the
dongle at least 20 cm (8 in) from people while it's plugged in (on the desk or
on a USB extension cable, not in a lap).

## Deploy

### 1. Cloud: one click

[![Launch Stack](https://s3.amazonaws.com/cloudformation-examples/cloudformation-launch-stack.png)](https://console.aws.amazon.com/cloudformation/home?region=us-east-1#/stacks/create/review?templateURL=https%3A%2F%2Fbutterfi-deploy-us-east-1.s3.us-east-1.amazonaws.com%2Fbutterfi.yaml&stackName=butterfi)

This opens CloudFormation in your own AWS account with the current release's
template. Leave the parameters as they are, tick the IAM acknowledgment, and
create the stack. It must stay in
**us-east-1**, the only region where Sidewalk works. The CLI route is in
[docs/self-hosted-owner-setup.md](docs/self-hosted-owner-setup.md).

| Parameter | Default | Description |
|-----------|---------|-------------|
| `SidewalkDestinationName` | `ButterFiDestination` | Sidewalk destination the devices send to |
| `ChunkTTLHours` | `2` | Hours before page chunks are deleted from DynamoDB (kept short for privacy) |

### 2. Devices

Each dongle needs its own Sidewalk identity, which a stack can't create for
you. Create one Sidewalk device profile for the whole school in
[AWS IoT Core](https://us-east-1.console.aws.amazon.com/iot/home?region=us-east-1#/wireless/sidewalk/profiles),
then either:

- **one device:** follow [docs/self-hosted-owner-setup.md](docs/self-hosted-owner-setup.md), or
- **a classroom:** run [scripts/bulk-provision-aws.py](scripts/bulk-provision-aws.py)
  ([docs/xiao-batch-provisioning.md](docs/xiao-batch-provisioning.md)).

Then flash each dongle with the
[release firmware](https://github.com/kevinl95/ButterFi/releases/latest/download/butterfi-xiao-sidewalk.uf2)
and its credential using the
[provisioning page](https://kevinl95.github.io/ButterFi/provision.html), and
connect it once near an Echo or Ring before it goes home with anyone.

To remove ButterFi from an AWS account, see
[Uninstall](docs/self-hosted-owner-setup.md#uninstall).

## Browser tools

All three run from GitHub Pages in Chrome or Edge (Web Serial needs HTTPS).
Source and local development: [web/README.md](web/README.md).

- [Student browser](https://kevinl95.github.io/ButterFi/browse.html): address
  bar, readable pages with clickable links, back, a progress bar, Save PDF, and
  a **New session** button that clears history on shared Chromebooks.
- [Provisioning](https://kevinl95.github.io/ButterFi/provision.html): flashes
  the firmware and writes each dongle's Sidewalk credential, one device or a
  whole batch.
- [Technical console](https://kevinl95.github.io/ButterFi/index.html): raw
  protocol view for debugging.

## Content policy (allowlist / blocklist)

Each stack has a `PolicyTable` of allowed and blocked domains, enforced in the
scraper on every page and every redirect, so a modified client can't get around
it. In order:

1. a domain on the **block** list is always denied;
2. if the **allow** list is not empty, only domains on it (and their subdomains)
   load;
3. otherwise the page loads.

The table starts empty (open web). Search still works in allow-only mode; each
result is checked when the student opens it.

Every safety check fails closed. If the policy can't be read, the page isn't
fetched. All fetches resolve through
[Cloudflare for Families](https://blog.cloudflare.com/introducing-1-1-1-1-for-families/)
(blocks malware and adult sites); if it can't be reached, nothing is fetched.
Addresses typed as IP numbers are refused, because the filter can't judge them.

Edit the lists with `scripts/manage-policy.py` (needs `boto3` and AWS
credentials for the school's account). Changes apply within about 60 seconds.

```bash
scripts/manage-policy.py block add ads.example doubleclick.net   # deny-list
scripts/manage-policy.py allow add wikipedia.org khanacademy.org # allow-only
scripts/manage-policy.py allow list                              # inspect
scripts/manage-policy.py block remove ads.example                # undo
```

## Privacy

Websites never see the student (the school's server fetches for them). The
neighbor's gateway can't read the encrypted Sidewalk traffic. The browser keeps
history in memory only, with no cookies or trackers. Search and URL text is
never logged or stored. Page content in DynamoDB is deleted after
`ChunkTTLHours`, and logs keep metadata only, for 7 days. Full statement for
schools and families: [PRIVACY.md](PRIVACY.md).

## Firmware

Most owners never build firmware: every
[GitHub Release](https://github.com/kevinl95/ButterFi/releases/latest) carries
`butterfi-xiao-sidewalk.uf2` and its `.sha256`, built by CI from the tagged
source in Nordic's pinned toolchain container. To reproduce a release:

```bash
podman run --rm -v "$PWD:/work/ButterFi:z" -w /work/ButterFi \
  ghcr.io/nrfconnect/sdk-nrf-toolchain:v3.2.4 -c scripts/ci-build-firmware.sh
```

Developer builds: [docs/xiao-build.md](docs/xiao-build.md). Firmware notes:
[firmware/xiao_nrf52840/README.md](firmware/xiao_nrf52840/README.md).
Bring-up and pilot checklist:
[docs/hardware-validation-checklist.md](docs/hardware-validation-checklist.md).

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

- Sidewalk is the bottleneck, not AWS. Chunks go out 3 at a time; bigger
  bursts once coincided with a gateway refusing the dongle until it was
  restarted.
- Sending downlinks is limited to 10 per second per AWS account
  (`SendDataToWirelessDevice`, adjustable). The downlink Lambda backs off and
  retries when throttled.
- Failed scrapes land in a dead-letter queue after 3 tries, with a CloudWatch
  alarm.

Rough cost for 1,000 students at about 10 queries a day each: about $5-10 a
month (Lambda $2-5, DynamoDB $1-3, SQS $0.50).

## Future work

- Content caching (serve popular pages without fetching again)
- Teacher-created pages in the ButterFi text format
- Usage dashboard for administrators (aggregate only; never per-student
  history, see [PRIVACY.md](PRIVACY.md))
- Firmware updates over Sidewalk
