// SPDX-License-Identifier: GPL-2.0-or-later
//! Host side of the XFlasher protocol (see protocol/SPEC.md).

pub const MAGIC: [u8; 4] = *b"XFLS";
pub const VERSION: u8 = 1;
pub const HEADER_LEN: usize = 16;
pub const MAX_PAYLOAD: usize = 4096;

#[derive(Debug, PartialEq, Eq)]
pub struct Frame {
    pub command: u8,
    pub flags: u16,
    pub seq: u32,
    pub payload: Vec<u8>,
}

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    Truncated,
    BadMagic,
    BadVersion,
    BadLength,
    BadCrc,
}

pub fn crc32(data: &[u8]) -> u32 {
    !data.iter().fold(!0u32, |mut crc, &byte| {
        crc ^= u32::from(byte);
        for _ in 0..8 {
            crc = (crc >> 1) ^ (0xEDB8_8320 & 0u32.wrapping_sub(crc & 1));
        }
        crc
    })
}

impl Frame {
    pub fn encode(&self) -> Result<Vec<u8>, Error> {
        if self.payload.len() > MAX_PAYLOAD {
            return Err(Error::BadLength);
        }
        let mut out = Vec::with_capacity(HEADER_LEN + self.payload.len() + 4);
        out.extend_from_slice(&MAGIC);
        out.push(VERSION);
        out.push(self.command);
        out.extend_from_slice(&self.flags.to_le_bytes());
        out.extend_from_slice(&self.seq.to_le_bytes());
        out.extend_from_slice(&(self.payload.len() as u32).to_le_bytes());
        out.extend_from_slice(&self.payload);
        let crc = crc32(&out);
        out.extend_from_slice(&crc.to_le_bytes());
        Ok(out)
    }

    /// Decodes exactly one complete frame. Stream resync is not handled here yet.
    pub fn decode(data: &[u8]) -> Result<Self, Error> {
        let le32 = |at: usize| u32::from_le_bytes([data[at], data[at + 1], data[at + 2], data[at + 3]]);
        if data.len() < HEADER_LEN + 4 {
            return Err(Error::Truncated);
        }
        if data[..4] != MAGIC {
            return Err(Error::BadMagic);
        }
        if data[4] != VERSION {
            return Err(Error::BadVersion);
        }
        let len = le32(12) as usize;
        if len > MAX_PAYLOAD || data.len() != HEADER_LEN + len + 4 {
            return Err(Error::BadLength);
        }
        if le32(HEADER_LEN + len) != crc32(&data[..HEADER_LEN + len]) {
            return Err(Error::BadCrc);
        }
        Ok(Self {
            command: data[5],
            flags: u16::from_le_bytes([data[6], data[7]]),
            seq: le32(8),
            payload: data[HEADER_LEN..HEADER_LEN + len].to_vec(),
        })
    }
}
