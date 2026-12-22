// SPDX-License-Identifier: GPL-2.0-or-later
use std::io::IsTerminal;

fn paint(code: &str, text: &str, terminal: bool) -> String {
    if terminal && std::env::var_os("NO_COLOR").is_none() {
        format!("\x1b[{code}m{text}\x1b[0m")
    } else {
        text.to_owned()
    }
}

pub fn ok(text: &str) {
    println!("{} {text}", paint("32", "✓", std::io::stdout().is_terminal()));
}

pub fn error(text: &str) {
    eprintln!("{} {text}", paint("31", "✗", std::io::stderr().is_terminal()));
}

pub fn title(text: &str) {
    println!("{}", paint("1", text, std::io::stdout().is_terminal()));
}

pub fn field(name: &str, value: impl std::fmt::Display) {
    println!("  {name:<14}{value}");
}
