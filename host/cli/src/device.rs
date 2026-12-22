// SPDX-License-Identifier: GPL-2.0-or-later
use std::error::Error;
use std::io::{Read, Write};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use serialport::{ClearBuffer, SerialPort, SerialPortType};
use xflasher::{Frame, HEADER_LEN, MAGIC, MAX_PAYLOAD};

const ESPRESSIF_VID: u16 = 0x303A;
/// Built-in USB-Serial-JTAG of the ESP32-S3, which is not our firmware.
const JTAG_PID: u16 = 0x1001;
/// The firmware uses PicoFlasher's IDs so that its PC tools work.
const PICOFLASHER_ID: (u16, u16) = (0x600D, 0x7001);
const TIMEOUT: Duration = Duration::from_secs(1);
const FLAG_RESPONSE: u16 = 0x0001;
const FLAG_ERROR: u16 = 0x0002;

pub fn candidates() -> Result<Vec<String>, serialport::Error> {
    Ok(serialport::available_ports()?
        .into_iter()
        .filter(|p| {
            matches!(&p.port_type, SerialPortType::UsbPort(usb)
                if (usb.vid, usb.pid) == PICOFLASHER_ID
                    || (usb.vid == ESPRESSIF_VID && usb.pid != JTAG_PID))
        })
        .map(|p| p.port_name)
        .collect())
}

fn autodetect() -> Result<String, Box<dyn Error>> {
    let mut ports = candidates()?;
    match ports.len() {
        0 => Err("no device found; connect the native USB port or pass --port".into()),
        1 => Ok(ports.remove(0)),
        _ => Err(format!("several devices ({}); pass --port", ports.join(", ")).into()),
    }
}

pub struct Device {
    port: Box<dyn SerialPort>,
    pub name: String,
    seq: u32,
}

impl Device {
    pub fn open(port: Option<String>) -> Result<Self, Box<dyn Error>> {
        let name = match port {
            Some(name) => name,
            None => autodetect()?,
        };
        let mut port = serialport::new(&name, 115_200)
            .timeout(TIMEOUT)
            .open()
            .map_err(|e| format!("cannot open {name}: {e}"))?;
        port.write_data_terminal_ready(true)?;
        port.clear(ClearBuffer::Input)?;
        // Varies between runs, so a late reply to an earlier run does not match.
        let seq = SystemTime::now().duration_since(UNIX_EPOCH)?.subsec_nanos();
        Ok(Self { port, name, seq })
    }

    fn fill(&mut self, buf: &mut [u8], deadline: Instant) -> Result<(), Box<dyn Error>> {
        let mut done = 0;
        while done < buf.len() {
            let left = deadline.saturating_duration_since(Instant::now());
            if left.is_zero() {
                return Err("timeout waiting for the device".into());
            }
            self.port.set_timeout(left)?;
            match self.port.read(&mut buf[done..]) {
                Ok(0) => return Err("device disconnected".into()),
                Ok(n) => done += n,
                Err(e) if e.kind() == std::io::ErrorKind::TimedOut => {}
                Err(e) => return Err(e.into()),
            }
        }
        Ok(())
    }

    fn read_frame(&mut self, deadline: Instant) -> Result<Frame, Box<dyn Error>> {
        let mut wire = vec![0; MAGIC.len()];
        self.fill(&mut wire, deadline)?;
        while wire != MAGIC {
            wire.remove(0);
            wire.push(0);
            self.fill(&mut wire[MAGIC.len() - 1..], deadline)?;
        }
        wire.resize(HEADER_LEN, 0);
        self.fill(&mut wire[MAGIC.len()..], deadline)?;
        let len = u32::from_le_bytes([wire[12], wire[13], wire[14], wire[15]]) as usize;
        if len > MAX_PAYLOAD {
            return Err("corrupt reply: payload too long".into());
        }
        wire.resize(HEADER_LEN + len + 4, 0);
        self.fill(&mut wire[HEADER_LEN..], deadline)?;
        Frame::decode(&wire).map_err(|e| format!("corrupt reply: {e:?}").into())
    }

    pub fn request(&mut self, command: u8, payload: &[u8]) -> Result<Vec<u8>, Box<dyn Error>> {
        self.seq = self.seq.wrapping_add(1);
        let request = Frame {
            command,
            flags: 0,
            seq: self.seq,
            payload: payload.to_vec(),
        };
        let wire = request.encode().map_err(|e| format!("bad request: {e:?}"))?;
        self.port.write_all(&wire)?;

        let deadline = Instant::now() + TIMEOUT;
        loop {
            let reply = self.read_frame(deadline)?;
            if reply.seq != self.seq || reply.command != command {
                continue;
            }
            if reply.flags == FLAG_RESPONSE | FLAG_ERROR && reply.payload.len() == 2 {
                let code = u16::from_le_bytes([reply.payload[0], reply.payload[1]]);
                return Err(format!("device error {code}").into());
            }
            if reply.flags != FLAG_RESPONSE {
                return Err("unexpected reply flags".into());
            }
            return Ok(reply.payload);
        }
    }
}
