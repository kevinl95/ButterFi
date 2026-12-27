#!/usr/bin/env bash
# Build the ButterFi release UF2 from a clean NCS workspace.
#
# Runs inside Nordic's toolchain container (ghcr.io/nrfconnect/sdk-nrf-toolchain,
# which provides west, cmake, ninja and the Zephyr SDK). The release workflow
# (.github/workflows/firmware-release.yml) runs it, and so can you, to reproduce
# a release locally:
#
#   podman run --rm -v "$PWD:/work/ButterFi:z" -w /work/ButterFi \
#     ghcr.io/nrfconnect/sdk-nrf-toolchain:v3.2.4 scripts/ci-build-firmware.sh
#
# Output: dist/butterfi-xiao-sidewalk.uf2 plus its .sha256.
#
# The SDK versions below are the ones the firmware is validated on. Change them
# only together with a hardware re-test: crypto/registration problems only
# show on a FRESH board (see the mbedTLS heap note in prj.sidewalk.conf).
set -euo pipefail

NCS_REVISION="${NCS_REVISION:-v3.2.4}"
# sdk-sidewalk main at the commit the firmware was validated against.
SIDEWALK_REVISION="${SIDEWALK_REVISION:-557c920df3207604a520f76850fa8e997f76544d}"

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORKSPACE="${NCS_WORKSPACE:-$(dirname "$REPO_ROOT")/ncs}"
OUT_DIR="${OUT_DIR:-$REPO_ROOT/dist}"
# Kept outside the workspace so CI's workspace cache never holds build output.
BUILD_DIR="${BUILD_DIR:-$(dirname "$REPO_ROOT")/build-butterfi}"
UF2_NAME="butterfi-xiao-sidewalk.uf2"

echo "== NCS $NCS_REVISION, sdk-sidewalk $SIDEWALK_REVISION, workspace $WORKSPACE"

if [[ ! -d "$WORKSPACE/.west" ]]; then
    west init -m https://github.com/nrfconnect/sdk-nrf --mr "$NCS_REVISION" "$WORKSPACE"
fi
(
    cd "$WORKSPACE"
    west update --narrow -o=--depth=1
)

# sdk-sidewalk is an NCS add-on, not part of the NCS manifest: check it out
# beside zephyr/ (build-xiao.sh expects $(dirname ZEPHYR_BASE)/sidewalk).
if [[ ! -d "$WORKSPACE/sidewalk/.git" ]]; then
    git init -q "$WORKSPACE/sidewalk"
    git -C "$WORKSPACE/sidewalk" remote add origin https://github.com/nrfconnect/sdk-sidewalk
fi
git -C "$WORKSPACE/sidewalk" fetch -q --depth=1 origin "$SIDEWALK_REVISION"
git -C "$WORKSPACE/sidewalk" checkout -q --detach FETCH_HEAD

SIDEWALK_BASE="$WORKSPACE/sidewalk" \
ZEPHYR_BASE="$WORKSPACE/zephyr" \
BUTTERFI_BUILD_DIR="$BUILD_DIR" \
BUTTERFI_EXTRA_CONF_FILE="prj.sidewalk.conf" \
BUTTERFI_INCLUDE_SIDEWALK=ON \
BUTTERFI_USB_CONTROL_DEBUG=OFF \
    "$REPO_ROOT/scripts/build-xiao.sh" rebuild

# Refuse to publish anything but the student release profile. A debug image
# would print the Bluetooth identity key (BT_LOG_SNIFFER_INFO) or expose a
# second USB port; a missing heap/SHA-512 setting breaks first-boot registration.
CONFIG="$BUILD_DIR/xiao_nrf52840/zephyr/.config"
[[ -f "$CONFIG" ]] || CONFIG="$BUILD_DIR/zephyr/.config"
require() {
    if ! grep -qx "$1" "$CONFIG"; then
        echo "release check failed: expected '$1' in $CONFIG" >&2
        exit 1
    fi
}
require "CONFIG_SIDEWALK=y"
require "CONFIG_PSA_WANT_ALG_SHA_512=y"
require "CONFIG_MBEDTLS_HEAP_SIZE=1024"
require "CONFIG_MBEDTLS_PSA_STATIC_KEY_SLOTS=y"
require "CONFIG_BT_RPA_SHARING=y"
require "# CONFIG_BT_LOG_SNIFFER_INFO is not set"
require "# CONFIG_BUTTERFI_LOG_CDC is not set"

UF2="$BUILD_DIR/xiao_nrf52840/zephyr/zephyr.uf2"
[[ -f "$UF2" ]] || UF2="$BUILD_DIR/zephyr/zephyr.uf2"
mkdir -p "$OUT_DIR"
cp "$UF2" "$OUT_DIR/$UF2_NAME"
(cd "$OUT_DIR" && sha256sum "$UF2_NAME" > "$UF2_NAME.sha256")

echo "== release checks passed"
cat "$OUT_DIR/$UF2_NAME.sha256"
