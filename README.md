# OWON PDS6062T / AKTAKOM ADS-2061M Linux USB Toolkit

Lightweight, zero-bloat C utilities for capturing waveforms, screenshots, and high-resolution plots from the **OWON PDS6062T** and rebranded **AKTAKOM ADS-2061M** digital storage oscilloscopes on Linux.

While official vendor software exists for Windows, this toolkit lets you grab raw data, export scaled CSV files, and render **1200×728** waveform bitmap plots directly from the Linux command line using `libusb-1.0`.

---

## Features

* **`owon_dump`** — Sends USB trigger commands to the oscilloscope (`VID 0x5345`, `PID 0x1234`), handles multi-frame bulk transfers cleanly, strips OWON's 12-byte response headers, and saves raw `.bin` waveform dumps or `.bmp` screen captures.
* **`owon_plot`** — Parses `wave.bin` (`SPB` format) and renders a high-resolution **1200×728** 24-bit `.bmp` oscilloscope plot with a 12×8 division graticule, ground reference markers, automatic **Vpp / Vmin / Vmax** readouts, **CH1** in red, **CH2** in yellow, and timebase info at the bottom.
* **`owon_bin2csv`** — Decodes `wave.bin` (supporting both 16-bit and 8-bit sample formats across `CH1` and `CH2`) and exports scaled `Time_s,CH1_V,CH2_V` data to `.csv`.

---

## Supported Oscilloscopes

This toolkit works with OWON **PDS-series** benchtop oscilloscopes (`VID 0x5345`, `PID 0x1234`) and their rebranded **AKTAKOM ADS-2000M/MV** equivalents that use the `SPB` binary USB protocol:

| Brand | Model(s) | Bandwidth / Channels |
| :--- | :--- | :--- |
| **AKTAKOM** | `ADS-2061M`, `ADS-2061MV` | 60 MHz, 2 Ch + Ext |
| **AKTAKOM** | `ADS-2062` | 60 MHz, 2 Ch + Ext |
| **AKTAKOM** | `ADS-2072M`, `ADS-2072MV` | 70 MHz, 2 Ch + Ext |
| **AKTAKOM** | `ADS-2102M`, `ADS-2102MV` | 100 MHz, 2 Ch + Ext |
| **AKTAKOM** | `ADS-2121MV` | 100 MHz, 2 Ch + Ext |
| **AKTAKOM** | `ADS-2221MV` | 100 MHz, 2 Ch + Ext |
| **OWON** | `PDS5022S`, `PDS5022T` | 25 MHz, 2 Ch + Ext |
| **OWON** | `PDS6042S`, `PDS6042T` | 40 MHz, 2 Ch + Ext |
| **OWON** | `PDS6062S`, `PDS6062T` | 60 MHz, 2 Ch + Ext |
| **OWON** | `PDS7062T` | 60 MHz, 2 Ch + Ext |
| **OWON** | `PDS7102T` | 100 MHz, 2 Ch + Ext |
| **OWON** | `PDS8102T` | 100 MHz, 2 Ch + Ext |

* **Hardware compatibility check:** Any OWON or OEM-rebranded oscilloscope (such as Lilliput, PeakTech, or Multicomp) that shows up in `lsusb` with ID `5345:1234` and exposes bulk endpoints `0x03` (OUT) and `0x81` (IN) will work with these utilities.
* **Not supported:** Newer OWON `SDS` / `XDS` benchtop scopes (e.g., `SDS6062`, `SDS7102`, `SDS5032E`) and screenless `VDS` USB scopes (`VDS1022`) use incompatible protocols (SCPI over LAN/USB or FPGA firmware upload).

---

## USB Protocol Details

The **AKTAKOM ADS-2061M** / **OWON PDS6062T** accepts only **four read-only ASCII trigger commands** over USB bulk transfers, used strictly to dump screen images and waveform sample data.

Per the OWON Oscilloscope PC Guidance Manual, the PDS6062T (`VID 0x5345`, `PID 0x1234`) communicates over USB bulk endpoints (**write to `0x03`**, **read from `0x81`**) without any line terminators (`\r` or `\n`).

### Supported USB Commands

| Command String | Response Format | What It Returns |
| :--- | :--- | :--- |
| `START` | `SPB` binary header + data | Dumps the active channel waveform samples and vertical/timebase metadata |
| `STARTBIN` | `.bin` binary dump | Dumps raw binary waveform data (same structure as `START`) |
| `STARTBMP` | `.bmp` image file | Captures a full bitmap screenshot of the current oscilloscope display |
| `STARTMEMDEPTH` | Deep-memory binary dump | Dumps the full acquisition memory buffer when deep memory mode is supported |

> **Note:** The PDS6062T firmware does not support remote control commands (such as SCPI) to adjust volts/div, timebase, vertical offset, or trigger levels over USB.

---

## Requirements

* Linux (`gcc`, `pkg-config`, `libusb-1.0-0-dev`)

On Debian / Ubuntu:
```bash
sudo apt update
sudo apt install build-essential pkg-config libusb-1.0-0-dev
