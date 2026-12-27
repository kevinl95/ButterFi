# ButterFi Shared Protocol

The wire protocol shared by the cloud stack, the firmware and the browser
pages. This file is the reference for all three.

## Scope and Limits

- One active request at a time per device
- Chrome-based browsers only
- USB CDC ACM transport between browser and device
- Sidewalk transport between device and cloud
- Chunked responses (brotli, gzip or plain) with explicit resend requests

## Sidewalk Frames

### Device to Cloud

All device-to-cloud frames use this header:

| Byte | Field | Notes |
|------|-------|-------|
| 0 | Message type | `0x01=query`, `0x02=resend` |
| 1 | Request ID | Rolling `0-255` request identifier |
| 2..N | Payload | Type-specific payload |

#### Query Frame

- Message type: `0x01`
- Payload: UTF-8 query string
- Example payload: `what is photosynthesis`

#### Resend Frame

- Message type: `0x02`
- Payload length: exactly 1 byte
- Payload byte 0: next needed chunk index
- Semantics: request the cloud to resume sending chunks from that index. A
  resend from index N also asserts that the host already holds chunks
  `0..N-1`.

### Cloud to Device

| Byte | Field | Notes |
|------|-------|-------|
| 0 | Message type | `0x81=response chunk` |
| 1 | Request ID | Matches the request |
| 2 | Chunk index | `0-254` |
| 3 | Total chunks | `1-255` |
| 4..N | Payload | Opaque response bytes (see note) |

The response bytes from every chunk (`4..N`), concatenated in chunk-index order,
form one payload that starts with a 1-byte **format flag**, followed by the
page bytes:

| Flag | Format | Browser decoder |
|------|--------|-----------------|
| `0x00` | Plain UTF-8 | `TextDecoder`; renders progressively from the received prefix |
| `0x01` | gzip | Native `DecompressionStream("gzip")` |
| `0x02` | Brotli | Google's reference decoder, vendored at `web/vendor/brotli-decode.js` (Chrome has no native brotli `DecompressionStream`) |

The scraper sends Brotli (quality 11) normally. It sends gzip only if its Brotli
Lambda layer is missing, and plain text only when compression wouldn't make the
page smaller. Compressed payloads decode once all chunks have arrived. The
firmware forwards these bytes to the browser without interpreting them (USB
frame `0x83`).

## USB Serial Frames

USB serial uses its own frame layer, so the browser can recover from partial
reads and resynchronize.

### Frame Layout

| Byte | Field | Notes |
|------|-------|-------|
| 0 | Sync 1 | `0x42` |
| 1 | Sync 2 | `0x46` |
| 2 | Version | `0x01` |
| 3 | Frame type | See registry below |
| 4 | Request ID | `0-255`, or `0` when not applicable |
| 5 | Flags | Reserved for now, send `0` |
| 6 | Payload length LSB | Little-endian payload length |
| 7 | Payload length MSB | Little-endian payload length |
| 8..N | Payload | Type-specific payload |
| N+1 | Checksum | XOR of bytes `2..N` |

### Browser to Device Frame Types

| Type | Name | Payload |
|------|------|---------|
| `0x01` | Host query submit | UTF-8 query string |
| `0x02` | Host resend request | 1 byte next needed chunk index |
| `0x03` | Host cancel request | Empty |
| `0x04` | Host ping | Optional opaque payload |
| `0x05` | Host status request | Empty |
| `0x06` | *(retired)* | Was "host config save"; never used. Don't reuse. |
| `0x07` | Host mfg write | Chunked write of the Sidewalk manufacturing page into `mfg_storage`. See below. |

### Device to Browser Frame Types

| Type | Name | Payload |
|------|------|---------|
| `0x81` | Device status | See status payload below |
| `0x82` | Uplink accepted | Empty |
| `0x83` | Response chunk | Sidewalk chunk payload without translation |
| `0x84` | Transfer complete | Empty |
| `0x85` | Transfer error | Error code + UTF-8 message |
| `0x86` | Pong | Optional opaque payload |
| `0x87` | Debug text | UTF-8 debug message |
| `0x88` | *(retired)* | Was "config saved". Don't reuse. |
| `0x89` | Mfg write ok | Optional UTF-8 success message. The credential is saved; the device reboots immediately and writes it to `mfg_storage` during that boot. |

### Host Mfg Write Payload

The Sidewalk manufacturing page (`mfg_storage`, 4096 bytes at flash offset
`0xEB000`) cannot be written by the UF2 bootloader used on this hardware —
it only accepts writes to its single known application region and silently
ignores blocks targeting any other address, including `mfg_storage`. The
browser provisioner therefore writes the credential over the already-running
runtime USB protocol instead of merging it into the UF2 image.

Frame type `0x07` payload layout:

| Byte | Field | Notes |
|------|-------|-------|
| 0..1 | Chunk offset | Little-endian, byte offset within the manufacturing page |
| 2..3 | Total length | Little-endian, total manufacturing page length in bytes |
| 4..N | Chunk data | Up to `USB.maxPayload - 4` bytes |

Chunks must arrive in order starting at offset 0 (a chunk with `offset == 0`
resets any previously buffered chunk state, so a failed upload can simply be
restarted). The device responds `0x82` (uplink accepted) after each
non-final chunk, and either `0x89` (mfg write ok) or `0x85` (transfer error,
code `0x08` if the credential could not be saved) after the final chunk.

Sidewalk write-protects `mfg_storage` at start-up until the next reset, so the
device can't write it while running. Instead it saves the credential in its own
NVS store, sends `0x89`, and reboots. Early in the next boot, before Sidewalk
starts, it copies the credential into `mfg_storage`, reads it back, and only
then deletes the saved copy (an interrupted write retries on the following
boot). The browser reconnects after the reboot and waits for a `0x81` status
frame to confirm the board came back up.

### Device Status Payload

| Byte | Field | Notes |
|------|-------|-------|
| 0 | Device state | `0=idle`, `1=serial-ready`, `2=sidewalk-starting`, `3=sidewalk-ready`, `4=busy`, `5=error`, `6=sidewalk-not-registered` |
| 1 | Link state | `0=unknown`, `1=ble`, `2=fsk`, `3=lora` |
| 2 | Active request ID | `0` if none |
| 3 | Signal (RSSI) | Signed dBm from the connected BLE gateway, `0` if no reading. Older firmware sends only bytes 0–2 |

`4=busy` is reported only while Sidewalk is up. If the link drops with a
request in flight, the state reads `2=sidewalk-starting` and byte 2 still
carries the active request ID, so the browser knows to wait before resuming.

### Transfer Error Payload

| Byte | Field | Notes |
|------|-------|-------|
| 0 | Error code | See registry below |
| 1..N | UTF-8 message | Optional human-readable detail |

Error code registry:

- `0x01`: invalid host frame
- `0x02`: device busy
- `0x03`: sidewalk unavailable
- `0x04`: cloud fetch failed
- `0x05`: transfer timed out
- `0x06`: protocol mismatch
- `0x07`: *(retired: was config save failed)*
- `0x08`: mfg write failed

## Implementation Notes

- The browser drives the transfer: it shows progress from `chunk index` and
  `total chunks`, asks for the next missing chunk (`0x02`) whenever the stream
  stalls, and treats the transfer as complete once it holds every chunk. The
  device's `0x84` is a confirmation, not a requirement.
- Transfers resume across a lost link or a device reboot. The browser keeps the
  chunks it has and, once the device reports `3=sidewalk-ready` again, sends
  `0x02` for the same request ID. The device adopts a resend for a request it
  isn't tracking, and a resend from index N marks chunks `0..N-1` as received
  so its own completion count can still finish. The cloud keeps chunks for
  `ChunkTTLHours`. A resend for a *different* active request is rejected.
- The browser never sends `0x02` before the first chunk of a request has
  arrived. Request IDs restart at 1 on each page load, and the scraper clears a
  request ID's old chunks only after it finishes fetching, so an early resend
  could return a page from an earlier session. If chunk 0 doesn't come within a
  minute online, the browser stops the page instead.
- While the device is online but no new chunk arrives, the browser backs off
  its resends (doubling gaps, at most once a minute) and stops the page after
  10 minutes, so a dead transfer doesn't keep spending a neighbor gateway's
  airtime. Time offline doesn't count toward that.
- When the browser finishes or abandons a request the device is still
  tracking, it releases it with `0x03` (cancel). A resulting `0x85` "request
  not active" is expected and ignored.
- The device rejects a second active host query while one request is in
  flight.
- When the browser opens the serial port (DTR goes high), the device sends a
  status frame at once.