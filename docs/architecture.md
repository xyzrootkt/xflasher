# Architecture

Host CLI (Rust) <-> USB CDC <-> transport -> protocol parser -> command handler -> memory backend

- `firmware/components/xfproto`: portable framing, no hardware dependencies.
- Memory backends share one interface: simulator first, then SPI NAND, then eMMC.
