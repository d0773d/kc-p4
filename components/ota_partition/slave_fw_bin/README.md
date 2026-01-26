# Slave Firmware Binary Directory

## Purpose
This directory stores the ESP32-C6 firmware binary that will be flashed to the P4's `slave_fw` partition and used for OTA updates.

## Instructions

### 1. Build the C6 Firmware
First, build the firmware for the ESP32-C6 co-processor:

```bash
cd <esp-hosted-repo>/slave
idf.py set-target esp32c6
idf.py build
```

The build will create: `slave/build/network_adapter.bin`

### 2. Copy Firmware to This Directory
Copy the built firmware binary to this directory:

```bash
cp <esp-hosted-repo>/slave/build/network_adapter.bin /path/to/this/directory/
```

Or alternatively:
```bash
cp <esp-hosted-repo>/slave/build/network_adapter.bin components/ota_partition/slave_fw_bin/
```

### 3. Build and Flash P4 Project
Once the firmware is in place, build and flash the P4 project:

```bash
idf.py build flash monitor
```

The build system will:
- Automatically detect the newest `.bin` file in this directory
- Flash it to the P4's `slave_fw` partition at offset `0x410000`
- The P4 will perform OTA update on the C6 on boot

## Multiple Firmware Support
You can place multiple firmware binaries in this directory:
- `network_adapter_v1.0.0.bin`
- `network_adapter_v1.1.0.bin`
- `network_adapter_v2.0.0.bin`

The build system will automatically select and flash the **newest** file based on modification timestamp.

## Updating C6 Firmware Later
To update the C6 with new firmware:

1. Copy the new firmware to this directory
2. Rebuild and reflash the P4:
   ```bash
   idf.py build flash
   ```
3. The P4 will automatically update the C6 on next boot

## Notes
- Only `.bin` files are processed
- Files must be valid ESP32 firmware images
- The firmware must match the ESP32-C6 target
- Typical firmware size: 1-3 MB
