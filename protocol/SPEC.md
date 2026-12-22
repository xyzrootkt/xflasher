# XFlasher protocol, version 1 (draft)

Transport: USB CDC ACM byte stream. All integers are little-endian.

## Frame

| Offset | Size | Field |
|--------|------|-------|
| 0      | 4    | Magic `58 46 4C 53` ("XFLS") |
| 4      | 1    | Version (`1`) |
| 5      | 1    | Command |
| 6      | 2    | Flags |
| 8      | 4    | Sequence |
| 12     | 4    | Payload length, 0..4096 |
| 16     | N    | Payload |
| 16+N   | 4    | CRC32 (IEEE, as in zlib) over bytes 0..16+N-1 |

## Flags

Bit 0: RESPONSE. Bit 1: ERROR (set together with RESPONSE). Other bits are zero.

## Rules

- The host has one request outstanding at a time.
- A response repeats the command and sequence of its request.
- A receiver drops invalid frames and rescans for the magic.
- After 500 ms without bytes, a receiver abandons a partial frame.
- The device sends no reply to a corrupt frame. The host retries after a timeout
  with the same sequence number.
- WRITE and ERASE will need duplicate detection before they are implemented,
  so that a retry never repeats a destructive operation by accident.

## Commands

| ID   | Name   | Notes |
|------|--------|-------|
| 0x01 | PING   | Response echoes the payload |
| 0x02 | INFO   | Response: firmware version, ASCII |
| 0x03 | STATUS | Response: `u8` state, 0 = idle |
| 0x04 | CAPS   | Response: `u32` max payload, `u8` backend (0 = none); geometry TBD |
| 0x10 | READ   | Payload TBD |
| 0x11 | VERIFY | Payload TBD |
| 0x20 | WRITE  | Reserved |
| 0x21 | ERASE  | Reserved |
| 0x7F | ABORT  | Cancel the current operation |

## Error response payload

`u16` code: 1 unknown command, 2 bad payload, 3 busy, 4 backend failure.
