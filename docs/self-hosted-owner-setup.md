# Owner setup (one device)

You own everything: the AWS account, the Sidewalk registration and the dongle.
For a classroom of dongles, use [xiao-batch-provisioning.md](./xiao-batch-provisioning.md)
instead of repeating steps 2-4 by hand.

## 1. Deploy the stack

[![Launch Stack](https://s3.amazonaws.com/cloudformation-examples/cloudformation-launch-stack.png)](https://console.aws.amazon.com/cloudformation/home?region=us-east-1#/stacks/create/review?templateURL=https%3A%2F%2Fbutterfi-deploy-us-east-1.s3.us-east-1.amazonaws.com%2Fbutterfi.yaml&stackName=butterfi)

The button opens CloudFormation in your account (pinned to us-east-1, the only
Sidewalk region) with the current release's template. Leave the
parameters as they are, tick the IAM acknowledgment, and create the stack. The stack creates the Sidewalk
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

## 2. Add the dongle in AWS

Open [Sidewalk in AWS IoT Core](https://us-east-1.console.aws.amazon.com/iot/home?region=us-east-1#/wireless/sidewalk/profiles)
(us-east-1).

1. **Once per school:** create a Sidewalk device profile. Every dongle shares
   it, so give it a general name such as `butterfi`.
2. **For each dongle:** go to Devices, open the **Sidewalk** tab, and choose
   **Provision device**.
   - Name: one per dongle, such as `butterfi-01`. Don't use students' names.
   - Profile: the one from step 1.
   - Destination: `ButterFiDestination` (or the name you gave the stack).
   - Choose **Next**, skip the optional AWS IoT thing, and create the device.
3. Open the new device and choose **Download device JSON file**. It is always
   called `certificate.json`, so rename it after the dongle, such as
   `butterfi-01.json`. It holds the dongle's private keys: don't email or share
   it, and never load it onto two dongles.

## 3. Set up the dongle

1. Download the [release firmware](https://github.com/kevinl95/ButterFi/releases/latest/download/butterfi-xiao-sidewalk.uf2).
2. Open the [provisioning page](https://kevinl95.github.io/ButterFi/provision.html)
   in Chrome or Edge. Select the firmware and the dongle's JSON file.
3. Double-tap the dongle's reset button so its `XIAO-BOOT` drive appears, select
   that drive, and write the firmware. The drive disappears when it's done. If
   the browser can't open the drive, copy the firmware file onto it yourself and
   click **I copied it myself**.
4. When the dongle restarts, click **Connect to dongle**. The page loads the
   credential, waits for another restart, and checks that the dongle is running.

## 4. First connection

Do this for every dongle before it goes home with anyone. Plug it in close to an
Echo or Ring that has Sidewalk turned on, open the
[student browser](https://kevinl95.github.io/ButterFi/browse.html), and connect.
It says "Sidewalk not registered" at first, usually for under a minute. When it
says "Sidewalk ready", load a page.

## Update or reuse a dongle

- **New firmware:** repeat step 3 with only the firmware selected. The dongle
  keeps its credential and registration.
- **New credential:** repeat step 3 with both files. The dongle drops its old
  registration, so repeat step 4 too. This needs firmware v1.0.2 or later.

## Uninstall

1. In AWS IoT Core, delete each dongle's Sidewalk device, then the device
   profile. The stack can't remove its destination while devices still use it.
2. In CloudFormation (us-east-1), delete the stack.
3. In CloudWatch, delete the log group whose name contains
   `DestinationManagerLambda`. That function runs during the deletion, so its log
   stays behind.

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
