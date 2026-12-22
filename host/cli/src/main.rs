// SPDX-License-Identifier: GPL-2.0-or-later
mod device;
mod ui;

use std::error::Error;
use std::process::ExitCode;
use std::time::Instant;

use clap::{Parser, Subcommand};

use crate::device::Device;

const CMD_PING: u8 = 0x01;
const CMD_INFO: u8 = 0x02;
const CMD_STATUS: u8 = 0x03;
const CMD_CAPS: u8 = 0x04;

/// XFlasher host tool
#[derive(Parser)]
#[command(version, about)]
struct Cli {
    /// Serial port (detected automatically if omitted)
    #[arg(short, long, global = true)]
    port: Option<String>,
    #[command(subcommand)]
    command: Command,
}

#[derive(Subcommand)]
enum Command {
    /// List connected devices
    List,
    /// Check the link and measure round-trip time
    Ping {
        #[arg(short, long, default_value_t = 4, value_parser = clap::value_parser!(u32).range(1..))]
        count: u32,
        /// Payload size in bytes (0..=4096)
        #[arg(short, long, default_value_t = 64, value_parser = clap::value_parser!(u16).range(0..=4096))]
        size: u16,
    },
    /// Show firmware information and capabilities
    Info,
    /// Show device status
    Status,
}

fn run(cli: Cli) -> Result<(), Box<dyn Error>> {
    if let Command::List = cli.command {
        let ports = device::candidates()?;
        if ports.is_empty() {
            return Err("no devices found".into());
        }
        ports.iter().for_each(|p| ui::ok(p));
        return Ok(());
    }

    let mut dev = Device::open(cli.port)?;
    match cli.command {
        Command::List => unreachable!("handled above"),
        Command::Ping { count, size } => {
            let data: Vec<u8> = (0..size).map(|i| i as u8).collect();
            let mut total = 0.0;
            for i in 1..=count {
                let start = Instant::now();
                if dev.request(CMD_PING, &data)? != data {
                    return Err("echoed data differs".into());
                }
                let ms = start.elapsed().as_secs_f64() * 1000.0;
                total += ms;
                ui::ok(&format!("{i}/{count}  {size} B  {ms:.2} ms"));
            }
            ui::field("average", format!("{:.2} ms", total / f64::from(count)));
        }
        Command::Info => {
            let version = dev.request(CMD_INFO, &[])?;
            let caps = dev.request(CMD_CAPS, &[])?;
            let [a, b, c, d, backend] = caps[..] else {
                return Err("malformed CAPS reply".into());
            };
            ui::title("XFlasher");
            ui::field("port", &dev.name);
            ui::field("firmware", String::from_utf8_lossy(&version));
            ui::field("max payload", format!("{} B", u32::from_le_bytes([a, b, c, d])));
            ui::field("backend", if backend == 0 { "none" } else { "unknown" });
        }
        Command::Status => match dev.request(CMD_STATUS, &[])?[..] {
            [0] => ui::ok("idle"),
            [state] => ui::field("state", state),
            _ => return Err("malformed STATUS reply".into()),
        },
    }
    Ok(())
}

fn main() -> ExitCode {
    match run(Cli::parse()) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            ui::error(&e.to_string());
            ExitCode::FAILURE
        }
    }
}
