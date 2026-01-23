# ESP32-P4 with C6 Co-processor OTA Flasher

This project demonstrates Over-The-Air (OTA) firmware updates for an ESP32-C6 co-processor from an ESP32-P4 host over SDIO using ESP-Hosted.

## Features

- **Host**: ESP32-P4
- **Co-processor**: ESP32-C6
- **Transport**: SDIO (working)
- **OTA Method**: Partition-based firmware update
- **Automatic Updates**: C6 firmware stored in P4 flash partition
- **Version Checking**: Prevents unnecessary updates when versions match

## Hardware Requirements

- ESP32-P4 development board
- ESP32-C6 module connected via SDIO
- SDIO interface properly configured

## Quick Start

### 1. Build C6 Firmware

First, you need to build the firmware for the ESP32-C6 co-processor using the ESP-Hosted slave project:

```bash
# Clone ESP-Hosted if you haven't already
git clone https://github.com/espressif/esp-hosted.git

# Navigate to the slave directory
cd esp-hosted/slave

# Set target to ESP32-C6
idf.py set-target esp32c6

# Build the firmware
idf.py build
```

This creates: `esp-hosted/slave/build/network_adapter.bin`

### 2. Copy C6 Firmware to P4 Project

Copy the built C6 firmware to the P4 project:

```bash
cp esp-hosted/slave/build/network_adapter.bin /path/to/this/project/components/ota_partition/slave_fw_bin/
```

### 3. Build and Flash P4 Project

Build and flash the P4 project:

```bash
# Set target to ESP32-P4
idf.py set-target esp32p4

# Build and flash
idf.py build flash monitor
```

The build system will automatically:
- Flash the P4 application
- Flash the C6 firmware to the P4's `slave_fw` partition (offset `0x410000`)

### 4. Observe OTA Update

When the P4 boots, it will:
1. Initialize ESP-Hosted and connect to the C6 over SDIO
2. Check the version compatibility
3. If needed, perform OTA update on the C6
4. Restart both devices

Look for these logs:
```
I (xxx) c6_ota_flasher: ESP32-P4 with C6 Co-processor OTA Flasher
I (xxx) c6_ota_flasher: Initializing ESP-Hosted...
I (xxx) c6_ota_flasher: Connecting to C6 co-processor over SDIO...
I (xxx) c6_ota_flasher: Using Partition OTA method
I (xxx) ota_partition: Starting Partition OTA from partition: slave_fw
I (xxx) ota_partition: Firmware verified - Size: xxxxx bytes, Version: x.x.x
I (xxx) ota_partition: Partition OTA completed successfully
I (xxx) c6_ota_flasher: OTA completed successfully
I (xxx) c6_ota_flasher: ********* Restarting P4 host to avoid sync issues **********************
```

## How It Works

### Architecture

```
┌─────────────────────────────────────────┐
│         ESP32-P4 (Host)                 │
│  ┌───────────────────────────────────┐  │
│  │  Flash Partitions                 │  │
│  │  ┌─────────────────────────────┐  │  │
│  │  │ ota_0  (P4 app)             │  │  │
│  │  ├─────────────────────────────┤  │  │
│  │  │ ota_1  (P4 app backup)      │  │  │
│  │  ├─────────────────────────────┤  │  │
│  │  │ slave_fw (C6 firmware)      │  │  │
│  │  │ 4MB @ 0x410000             │  │  │
│  │  └─────────────────────────────┘  │  │
│  └───────────────────────────────────┘  │
│                │                         │
│                │ SDIO                    │
│                ▼                         │
└────────────────┼─────────────────────────┘
                 │
        ┌────────┴────────┐
        │   ESP32-C6      │
        │  (Co-processor) │
        │                 │
        │  [Receives OTA] │
        └─────────────────┘
```

### Update Process

1. **Initialization**: P4 initializes ESP-Hosted and connects to C6 over SDIO
2. **Version Check**: P4 queries C6's current firmware version
3. **Version Compare**: P4 compares C6's version with firmware in `slave_fw` partition
4. **OTA Transfer** (if needed):
   - P4 reads firmware from `slave_fw` partition
   - Sends firmware to C6 in chunks over SDIO
   - C6 validates and writes to its OTA partition
5. **Activation**: C6 switches to new firmware
6. **Restart**: Both devices restart to sync

## Updating C6 Firmware Later

To update the C6 with new firmware:

1. Build new C6 firmware:
   ```bash
   cd esp-hosted/slave
   idf.py build
   ```

2. Copy new firmware:
   ```bash
   cp esp-hosted/slave/build/network_adapter.bin /path/to/this/project/components/ota_partition/slave_fw_bin/
   ```

3. Rebuild and reflash P4:
   ```bash
   idf.py build flash
   ```

The P4 will automatically update the C6 on next boot!

## Multiple Firmware Support

You can store multiple firmware versions in the `slave_fw_bin` directory:
```
slave_fw_bin/
├── network_adapter_v1.0.0.bin
├── network_adapter_v1.1.0.bin
└── network_adapter_v2.0.0.bin
```

The build system automatically selects and flashes the **newest** file (by modification timestamp).

## Configuration

### Menuconfig Options

Access configuration via:
```bash
idf.py menuconfig
```

Navigate to: **ESP-Hosted Slave OTA Config**

Options:
- **OTA Method**: Partition OTA (fixed)
- **OTA Partition Label**: `slave_fw` (default)
- **Version Checking**:
  - Host-Slave version compatibility check (enabled by default)
  - Skip OTA if versions match (enabled by default)

### Partition Table

The project uses a custom partition table (`partitions.csv`):

| Partition   | Type | SubType | Offset     | Size | Purpose                |
|-------------|------|---------|------------|------|------------------------|
| nvs         | data | nvs     | 0x9000     | 16K  | Non-volatile storage   |
| otadata     | data | ota     | 0xd000     | 8K   | OTA data               |
| phy_init    | data | phy     | 0xf000     | 4K   | PHY init data          |
| ota_0       | app  | ota_0   | 0x10000    | 2M   | P4 app (active)        |
| ota_1       | app  | ota_1   | 0x210000   | 2M   | P4 app (backup)        |
| **slave_fw**| data | 0x40    | **0x410000**| **4M**| **C6 firmware**       |

The `slave_fw` partition stores the C6 firmware binary.

## Troubleshooting

### No firmware found warning

```
⚠️  WARNING: Partition OTA is enabled but no slave firmware found!
```

**Solution**: Copy C6 firmware to `components/ota_partition/slave_fw_bin/`

### Version mismatch warnings

```
W (xxx) c6_ota_flasher: Version mismatch: Host [X.Y.Z] > Co-proc [A.B.C]
```

**Explanation**: Host and C6 firmware have different API versions. OTA will proceed to update C6.

### OTA not required

```
I (xxx) c6_ota_flasher: OTA not required - firmware versions match
```

**Explanation**: C6 already has the latest firmware. No update needed.

### OTA failed

```
E (xxx) c6_ota_flasher: OTA failed: ESP_FAIL
```

**Solutions**:
1. Check SDIO connection
2. Verify C6 firmware is valid
3. Check partition table is correct
4. Ensure C6 is powered and responsive

## Project Structure

```
.
├── CMakeLists.txt              # Root build file
├── partitions.csv              # Partition table with slave_fw
├── sdkconfig.defaults          # Default configuration (OTA enabled)
├── main/
│   ├── CMakeLists.txt          # Main component build
│   ├── main.c                  # OTA implementation
│   └── Kconfig.projbuild       # Configuration options
├── components/
│   ├── ota_partition/          # OTA partition component
│   │   ├── CMakeLists.txt      # Auto-flash integration
│   │   ├── ota_partition.c     # Partition OTA implementation
│   │   ├── ota_partition.h     # Public API
│   │   └── slave_fw_bin/       # C6 firmware storage
│   │       ├── .gitkeep
│   │       └── README.md
│   └── common_ota_scripts/     # CMake helper scripts
│       ├── find_newest_firmware.cmake
│       └── flash_selected_firmware.cmake
└── README.md                   # This file
```

## Advanced Usage

### Force OTA Even When Versions Match

Disable version check in menuconfig:
```
ESP-Hosted Slave OTA Config → OTA Verification Options
→ [ ] Skip OTA if slave firmware versions match
```

### Debug OTA Process

Enable debug logs:
```bash
idf.py menuconfig
# Component config → Log output → Default log verbosity → Debug
```

### Custom Partition Offset

Edit `partitions.csv` to change the `slave_fw` partition offset and size.

## Build System Integration

The build system automatically:
1. Scans `slave_fw_bin/` for `.bin` files
2. Selects the newest file by timestamp
3. Flashes it to the `slave_fw` partition during `idf.py flash`
4. Shows warnings if no firmware is present

## License

This project is licensed under the Apache License 2.0.

## Support

For issues and questions:
- ESP-Hosted: https://github.com/espressif/esp-hosted
- ESP-IDF: https://github.com/espressif/esp-idf
