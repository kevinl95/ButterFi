# Owner setup (one device)

You own everything: the AWS account, the Sidewalk registration and the dongle.
For a classroom of dongles, use [xiao-batch-provisioning.md](./xiao-batch-provisioning.md)
instead of repeating steps 2-4 by hand.

## 1. Deploy the stack

[![Launch Stack](https://s3.amazonaws.com/cloudformation-examples/cloudformation-launch-stack.png)](https://console.aws.amazon.com/cloudformation/home?region=us-east-1#/stacks/create/review?templateURL=https%3A%2F%2Fbutterfi-deploy-us-east-1.s3.us-east-1.amazonaws.com%2Fbutterfi.yaml&stackName=butterfi)

The button opens CloudFormation in your account (pinned to us-east-1, the only
Sidewalk region) with the current release's template. Tick the IAM
acknowledgment and create the stack. The stack creates the Sidewalk
destination, Lambdas, queue, tables, logs and alarms. It does not create device
credentials.

From the CLI instead: the template is over CloudFormation's 51,200-byte
direct-upload limit, so `deploy` stages it in an S3 bucket of yours (any
us-east-1 bucket):

```bash
BUCKET="butterfi-cfn-$(aws sts get-caller-identity --query Account --output text)"
aws s3 mb "s3://$BUCKET" --region us-east-1   # once
aws cloudformation deploy \
  --template-file template.yaml \
  --s3-bucket "$BUCKET" \
  --stack-name butterfi \
  --capabilities CAPABILITY_IAM \
  --region us-east-1
```

## 2. Create the Sidewalk device

In AWS IoT Wireless (us-east-1):

1. Create a Sidewalk device profile, if you don't have one.
2. Create a Sidewalk wireless device with that profile and the stack's
   `SidewalkDestinationName` output (default `ButterFiDestination`).
3. Download the device's combined `certificate.json`.

## 3. Flash the dongle

1. Download the [release firmware](https://github.com/kevinl95/ButterFi/releases/latest/download/butterfi-xiao-sidewalk.uf2).
2. Open the [provisioning page](https://kevinl95.github.io/ButterFi/provision.html)
   in Chrome or Edge. Select the UF2 and the `certificate.json`.
3. Double-tap the board's reset button so its `XIAO-BOOT` drive appears, select
   that drive, and write the firmware. The board may vanish before the write
   finishes; that is normal for this bootloader.
4. When the board reboots, click **Connect runtime serial**. The page writes the
   credential over USB (the bootloader can't write that flash area), waits for
   the reboot, and confirms the firmware is running.

## 4. First connection

Put the dongle near a Sidewalk gateway (any Echo or Ring with Sidewalk turned
on, yours or a neighbor's). The first registration takes about half a minute.
Then open the [student browser](https://kevinl95.github.io/ButterFi/browse.html)
and load a page.

## Only have CLI exports?

The page reads `certificate.json` directly. If you have the JSON from
`aws iotwireless get-wireless-device` and `get-device-profile` instead, convert
them first (needs the
[Sidewalk SDK](https://github.com/nrfconnect/sdk-sidewalk) via `SIDEWALK_BASE`):

```bash
python3 scripts/build-sidewalk-credential.py \
  --wireless-device-json provisioning/aws/device/wireless_device.json \
  --device-profile-json provisioning/aws/device_profile.json \
  --basename my-device \
  --output-dir provisioning/credentials
```

Upload the resulting `.hex` or `.bin` in place of `certificate.json`.
`provisioning/` is gitignored because these files hold the device's private
keys.

## Your own Launch Stack button (forks)

The template URL must be an S3 object AWS can reach over HTTPS (GitHub Pages
won't work), and the Brotli layer zip named by `BrotliLayerKey` must be in the
same bucket (`ArtifactBucket`).
[publish-template.yml](../.github/workflows/publish-template.yml) uploads both
on every release. URL-encode your template URL into
`...#/stacks/create/review?templateURL=<encoded>&stackName=butterfi`.
