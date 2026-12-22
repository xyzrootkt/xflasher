// SPDX-License-Identifier: GPL-2.0-or-later
use xflasher::{Error, Frame};

const VECTORS: &str = include_str!("../../../tests/protocol/vectors.txt");

fn unhex(s: &str) -> Vec<u8> {
    if s == "-" {
        return Vec::new();
    }
    (0..s.len())
        .step_by(2)
        .map(|i| u8::from_str_radix(&s[i..i + 2], 16).unwrap())
        .collect()
}

#[test]
fn shared_vectors() {
    for line in VECTORS.lines() {
        let f: Vec<&str> = line.split_whitespace().collect();
        let frame = Frame {
            command: f[1].parse().unwrap(),
            flags: f[2].parse().unwrap(),
            seq: f[3].parse().unwrap(),
            payload: unhex(f[4]),
        };
        let mut wire = unhex(f[5]);
        assert_eq!(frame.encode().unwrap(), wire, "{}", f[0]);
        assert_eq!(Frame::decode(&wire), Ok(frame), "{}", f[0]);
        *wire.last_mut().unwrap() ^= 1;
        assert_eq!(Frame::decode(&wire), Err(Error::BadCrc));
    }
}
