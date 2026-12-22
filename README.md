# aQBH — ads Quantum Black Hole

A sleek, standalone, Pi-hole-inspired **network-wide DNS ad & tracker blackhole** running directly on an **ESP32-C3 Super Mini** or **ESP32-C6** (4 MB flash).

No Raspberry Pi, no SD card wear, no Linux maintenance — just plug an ESP32 into USB power, connect it to your Wi-Fi, and point your router or device DNS to **aQBH**.

---

## Features

- **Fast Non-Blocking UDP DNS Server (Port 53)**
  - Dedicated FreeRTOS task using POSIX non-blocking UDP sockets (`select`) for sub-millisecond local block responses.
  - **32 concurrent upstream forwarding slots** with automatic retry and secondary DNS failover (defaults: `1.1.1.1` → `9.9.9.9`).
  - **Pi-hole-compatible NULL IP blocking** (`0.0.0.0` for `A`, `::` for `AAAA`, empty `NOERROR`/NODATA for `HTTPS`/`SVCB`/other types) or optional `NXDOMAIN` mode.
  - Local hostname resolution: `aqbh.lan` and `aqbh.local` resolve directly to the ESP32's IP.
- **112,000+ Ad & Tracker Domains in Flash (Zero-RAM Lookup)**
  - Pre-compiled from **StevenBlack Unified Hosts** + **OISD Small** (~156,780 raw domains → **112,595 deduplicated root/parent domains**).
  - Stored in a dedicated 1,088 KB flash partition (`0x2D0000`) as a sorted array of **64-bit FNV-1a hashes** (capacity up to **139,262 domains**).
  - Memory-mapped directly from flash via `esp_partition_mmap` (with automatic `esp_partition_read` fallback) — $O(\log N)$ binary search (~17 comparisons, < 50 µs) using **0 bytes of RAM**.
  - **Parent-domain wildcard matching**: blocking `doubleclick.net` automatically blocks `ad.sub.doubleclick.net`.
  - Update the blocklist wirelessly over the web UI (or via USB-C in ~4 seconds) without recompiling firmware.
- **Modern Glassmorphic Web Dashboard (Port 80)**
  - Self-contained dark-mode UI served directly from flash (zero external CDN dependencies) with a custom quantum black hole SVG favicon (`/favicon.svg`) and live **hardware badge** (`ESP32-C6` / `ESP32-C3 Super Mini`) in the header.
  - **Web OTA Flashing**: Flash new firmware (`firmware.bin`) or ad blocklists (`blocklist.bin`) directly over Wi-Fi from the **Settings & Wi-Fi** tab with a live progress bar (dual `ota_0`/`ota_1` partitions).
  - Live KPIs: Total Queries, Ads Vaporized, Blackhole Ratio progress bar, Event Horizon blocklist size, Free RAM, Uptime, and Wi-Fi RSSI.
  - **Flexible Pause Controls**: Pause for **5 min**, **30 min**, or **Pause Indefinitely** (persisted across reboots), with 1-click **Resume**.
  - Top Blocked Domains & Top Clients tables.
  - Filterable Recent DNS Query Log (80-entry ring buffer) with **1-click Allow / Block** buttons.
  - Persistent **Custom Blocklist & Allowlist** (stored in LittleFS).
  - Built-in **Wi-Fi Scanner**, Static IP configuration, and Upstream DNS settings.
- **Captive Portal Setup Mode**
  - When unconfigured (or if Wi-Fi is unreachable), boots into AP **`aQBH-Setup`** (`192.168.4.1`) with captive portal DNS/HTTP redirects.
- **USB-C Serial CLI (115200 baud)**
  - Configure Wi-Fi, static IP, upstream DNS, test domains against the blocklist, and inspect live stats right from a terminal.

---

## Hardware Requirements

- **ESP32-C3 Super Mini** (4 MB flash, USB-Serial/JTAG) — default PlatformIO environment `esp32-c3-supermini` (uses `DIO` flash mode and `15 dBm` Wi-Fi TX power for rock-solid stability on compact ceramic antennas).
- **ESP32-C6** development board with at least **4 MB flash** (tested on `ESP32-C6FH4` via USB-Serial/JTAG) — PlatformIO environment `esp32-c6`.
- USB-C cable for flashing and power (draws < 150 mA in operation).

> **Other ESP32 variants (ESP32, ESP32-S3):** The firmware uses standard Arduino-ESP32 / ESP-IDF 5.x APIs (`WiFi`, `WebServer`, `LittleFS`, `Preferences`, `esp_partition_mmap`, POSIX sockets). You can adapt `board` and `build_flags` in `platformio.ini` for any ESP32 board with ≥ 4 MB flash.

---

## Architecture

### Blocking Precedence
Every incoming DNS query is evaluated in strict order:
1. **Custom Allowlist** (exact domain + parent domains) → **Forward**
2. **Global Blocking Enabled / Pause Timer** → if paused (5m, 30m, or indefinitely), **Forward**
3. **Custom Blocklist** (exact domain + parent domains) → **Block**
4. **Flash Blocklist** (64-bit FNV-1a binary search on exact domain + parent domains) → **Block**
5. **Default** → **Forward** to upstream DNS

### 4 MB Dual-OTA Flash Partition Layout (`partitions.csv`)

| Partition | Type / SubType | Offset | Size | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `nvs` | `data / nvs` | `0x009000` | 20 KB | Wi-Fi credentials, static IP, upstream DNS, settings |
| `otadata` | `data / ota` | `0x00E000` | 8 KB | Bootloader active OTA slot selector |
| `app0` | `app / ota_0` | `0x010000` | 1,408 KB | aQBH firmware slot A (~1.25 MB used) |
| `app1` | `app / ota_1` | `0x170000` | 1,408 KB | aQBH firmware slot B (for wireless Web OTA updates) |
| `blocklist` | `data / 0x80` | `0x2D0000` | 1,088 KB | Sorted 64-bit FNV-1a hash binary (up to 139,262 entries) |
| `littlefs` | `data / spiffs` | `0x3E0000` | 128 KB | Custom allowlist (`/allowlist.txt`) & blocklist (`/blocklist.txt`) |

### Blocklist Binary Format (`EHBL` v1)
- **Header (16 bytes, little-endian):** `magic` (`0x4548424C` / `"EHBL"`), `version` (`1`), `count` (`uint32`), `crc32` (`uint32`).
- **Body (`count × 8` bytes):** Strictly ascending sorted `uint64_t` FNV-1a hashes of lowercase domain names (no trailing dot).

---

## Quick Start

### 1. Prerequisites
- Python 3.10+ (`uv` or `pip`)
- `esptool` (included with PlatformIO or installable via `pip install esptool`)

### 2. Clone & Set Up PlatformIO
```bash
git clone https://github.com/badmark/aQBH.git
cd aQBH

# Create a local virtualenv and install PlatformIO
uv venv .venv
uv pip install --python .venv/bin/python platformio
```
*(Or with standard `pip`: `python3 -m venv .venv && .venv/bin/pip install platformio`.)*

### 3. Build & Flash Firmware
Connect your board via USB-C (adjust `upload_port` in `platformio.ini` if not `/dev/ttyACM0`, e.g. `/dev/ttyUSB0` or `COM3`):
```bash
# ESP32-C3 Super Mini (default environment)
.venv/bin/pio run -e esp32-c3-supermini -t upload

# ESP32-C6
.venv/bin/pio run -e esp32-c6 -t upload
```

### 4. Compile & Flash the Ad Blocklist
Fetch the latest **StevenBlack Unified Hosts** + **OISD Small** lists, deduplicate parent domains, compile into `data/blocklist.bin`, and flash directly to the `blocklist` partition (`0x1E0000`):
```bash
python3 tools/build_blocklist.py --output data/blocklist.bin --flash /dev/ttyACM0
```

---

## Initial Setup

### Option A: Wi-Fi Captive Portal
1. On your phone or laptop, connect to the open Wi-Fi network **`aQBH-Setup`**.
2. Open a browser to **`http://192.168.4.1`** (most devices open the portal automatically).
3. Go to **Settings & Wi-Fi**, scan/select your Wi-Fi SSID, enter your password, optionally configure a **Static IP** (recommended for a DNS server), and click **Save & Reboot**.

### Option B: USB-C Serial CLI
Open `/dev/ttyACM0` at **115200 baud** (e.g., `pio device monitor`, `minicom`, `screen`, or `picocom`) and run:
```text
wifi YourSSID YourPassword
```
Optionally assign a static IP:
```text
static 192.168.1.53 192.168.1.1 255.255.255.0
```

### Serial CLI Command Reference

| Command | Description |
| :--- | :--- |
| `help` | List all available commands |
| `status` | Show Wi-Fi mode/IP, blocklist count, mmap status, query counters, free heap, uptime |
| `wifi <ssid> <password>` | Save Wi-Fi credentials to NVS and reboot |
| `static <ip> <gw> <mask>` | Enable static IP configuration and reboot |
| `dhcp` | Switch back to DHCP and reboot |
| `dns <ip1> [ip2]` | Update primary (and optional secondary) upstream DNS servers |
| `block <domain>` | Add a domain to the persistent custom blocklist |
| `allow <domain>` | Add a domain to the persistent custom allowlist |
| `test <domain>` | Check whether a domain is blocked or forwarded |
| `reboot` | Reboot the ESP32 |

---

## Using aQBH on Your Network

Once connected to your Wi-Fi, aQBH prints its IP address on the serial console (and advertises `http://aqbh.local`):

- **Network-wide blocking (recommended):** In your router's **DHCP / LAN DNS settings**, set the Primary DNS server to your ESP32's IP address (and leave Secondary DNS blank or pointing to the same IP so devices don't bypass the filter).
- **Single-device testing:**
  - **Linux / macOS:** `dig @<ESP-IP> doubleclick.net` (should return `0.0.0.0`) and `dig @<ESP-IP> example.com` (should return real IP).
  - **Windows:** `nslookup doubleclick.net <ESP-IP>`
  - **iOS / Android:** Set DNS manually to `<ESP-IP>` in your Wi-Fi network settings.

---

## Updating & Customizing Blocklists

Re-run `tools/build_blocklist.py` anytime to refresh lists and flash only the blocklist partition:

```bash
# Refresh default lists (StevenBlack + OISD Small) and flash (auto-detects C3/C6)
python3 tools/build_blocklist.py --output data/blocklist.bin --flash /dev/ttyACM0

# Include additional local hosts/domain files
python3 tools/build_blocklist.py --input my_extra_domains.txt --output data/blocklist.bin --flash /dev/ttyACM0

# Use ONLY your own local list(s) without fetching online sources
python3 tools/build_blocklist.py --no-default --input my_hosts.txt --output data/blocklist.bin --flash /dev/ttyACM0
```

Supported input formats: standard `hosts` files (`0.0.0.0 example.com`, `127.0.0.1 example.com`), plain domain lists (`example.com`), wildcard lists (`*.example.com`), and Adblock-style domain lines (`||example.com^`).

---

## Web Dashboard & HTTP API

Open `http://<ESP-IP>` (or `http://aqbh.local` / `http://aqbh.lan`) in any browser.

| Method & Endpoint | Description |
| :--- | :--- |
| `GET /` | Modern dark-mode aQBH dashboard UI |
| `GET /favicon.svg` | Quantum Black Hole SVG favicon |
| `GET /api/stats` | JSON stats (counters, % blocked, top blocked domains, top clients, heap, uptime, IP/RSSI) |
| `POST /api/stats/reset` | Reset query counters and top tables |
| `GET /api/queries` | Recent 80 DNS queries (age, client IP, type, domain, status) |
| `POST /api/toggle` | `enabled=0\|1` (pause indefinitely / resume) or `minutes=<N>` (timed pause) |
| `GET /api/lists` | JSON custom `block` and `allow` domain arrays |
| `POST /api/lists/add` | `kind=block\|allow&domain=<domain>` |
| `POST /api/lists/remove` | `kind=block\|allow&domain=<domain>` |
| `GET /api/settings` | Current network & DNS settings |
| `POST /api/settings` | Update Wi-Fi, static IP, upstream DNS, blocking mode, and reboot |
| `POST /api/ota/firmware` | Multipart upload of `firmware.bin` for wireless Web OTA firmware flashing |
| `POST /api/ota/blocklist` | Multipart upload of `blocklist.bin` (`EHBL`) to update the flash blocklist over Wi-Fi |
| `GET /api/wifi/scan` | Scan nearby Wi-Fi networks |
| `POST /api/reboot` | Reboot the ESP32 |

### Flashing Over Wi-Fi (Web OTA)
Once the dual-OTA partition layout is flashed once over USB-C, future updates can be flashed wirelessly:
- **Browser**: Open `http://<ESP-IP>` → **Settings & Wi-Fi** → **Web Flash / Over-the-Air (OTA) Update**, choose `firmware.bin` or `blocklist.bin`, and click **Flash**.
- **CLI (`curl`)**:
  ```bash
  # Flash firmware over Wi-Fi
  curl -F "file=@.pio/build/esp32-c6/firmware.bin" http://192.168.86.176/api/ota/firmware

  # Flash updated blocklist over Wi-Fi
  curl -F "file=@data/blocklist.bin" http://192.168.86.176/api/ota/blocklist
  ```

---

## Project Structure

```text
.
├── platformio.ini           # Multi-board PlatformIO config (ESP32-C3 Super Mini & ESP32-C6)
├── partitions.csv           # Custom 4 MB flash partition table (app0 + 2 MB blocklist + littlefs)
├── tools/
│   └── build_blocklist.py   # Fetches, deduplicates, hashes, and flashes the binary blocklist
└── src/
    ├── main.cpp             # Boot sequence, Wi-Fi STA/AP management, mDNS, USB Serial CLI
    ├── config.h             # Persistent NVS configuration (Wi-Fi, static IP, upstream DNS)
    ├── blocklist.h/.cpp     # Flash-mapped FNV-1a binary search + LittleFS custom lists
    ├── dns_server.h/.cpp    # Non-blocking POSIX UDP port 53 server & concurrent forwarder
    ├── stats.h/.cpp         # Thread-safe counters, query ring buffer, top domains/clients
    ├── web_server.h/.cpp    # HTTP REST API, /favicon.svg, & captive portal redirect handlers
    └── web_ui.h             # Embedded glassmorphic aQBH dashboard HTML/CSS/JS + SVG favicon
```

---

## Troubleshooting

- **Dashboard doesn't load after connecting to Wi-Fi:**
  - Verify your device can route to the ESP32's IP address (watch out for double-NAT or guest Wi-Fi **AP / Client Isolation**).
- **DNS queries time out or fail to resolve:**
  - If your router/network blocks direct outbound UDP 53 to `1.1.1.1` / `9.9.9.9`, change **Primary/Secondary Upstream DNS** in **Settings & Wi-Fi** (or run `dns <router-or-internal-dns>` over serial).
- **Resetting Wi-Fi credentials / Factory Reset:**
  - Send `wifi <new_ssid> <new_pass>` over serial, or erase flash with `esptool --port /dev/ttyACM0 erase-flash` and re-flash firmware + blocklist.

---

## License

MIT + No Claude
