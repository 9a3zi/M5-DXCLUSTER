# M5-CLUSTER (M5-DXCLUSTER)

**Standalone amateur radio DX Cluster monitor for M5Stack Tab5.**

Developed by **9A3ZI** · Firmware V0.5 · ESP-IDF 5.4.4

M5-CLUSTER receives DX spots over Wi-Fi from a Telnet DX Cluster server and displays them on the Tab5 touchscreen. It provides audible alerts for custom callsign/prefix watch lists and DX expeditions, without requiring a PC or a connected transceiver.

![Main DX Cluster screen](images/main.png)

## Features

- Live DX Cluster spots with UTC time, callsign, frequency, mode, spotter and comment.
- Band and mode filters, WATCH ONLY filter and spot history navigation.
- Custom callsign/prefix watch list with touchscreen editing.
- Automatic DX expedition callsign list from [NG3K ADXO](https://www.ng3k.com/Misc/adxoplain.html).
- Audible alerts with adjustable volume (0–100%) and duration (1–60 seconds), test and stop controls.
- Wi-Fi, cluster server, callsign and QTH locator configuration directly on the touchscreen.
- Persistent settings in NVS, device information and factory reset with confirmation.
- Startup animation with the configured callsign (default: 9A3ZI).
- Configurable screen-off timer with touch-to-wake.
- No SD card or external radio required.

## Hardware and software
!!! NOW available  for android 6 and above

- M5Stack Tab5 (ESP32-P4).
- Wi-Fi network with Internet access.
- ESP-IDF v5.4.4 for building the firmware.

The included BSP supports ILI9881C and ST7123 display variants. ST7121 hardware may require an updated BSP.

## Build and flash

Open an ESP-IDF 5.4.4 terminal and run:

```sh
git clone https://github.com/9a3zi/M5-DXCLUSTER.git
cd M5-DXCLUSTER
idf.py set-target esp32p4
idf.py build
idf.py -p COMxx flash monitor
```

Replace `COMxx` with the serial port of your Tab5 (for example, `COM5`). On Linux, use the appropriate `/dev/ttyACM*` or `/dev/ttyUSB*` device. Exit the serial monitor with `Ctrl+]`.

## Initial setup

![Setup menu](images/setup.png)

1. Open **SETUP > WIFI SETUP** and enter your Wi-Fi SSID and password.
2. Select **SAVE & CONNECT**.
3. Open **SETUP > CLUSTER SETUP** and enter your amateur radio callsign, DX Cluster hostname, Telnet port and Maidenhead grid locator.
4. Select **SAVE & CONNECT** to store the settings and restart the device.
5. Wait for the cluster connection and incoming DX spots.

Choose a DX Cluster server that supports callsign-based Telnet login without a password. Do not publish personal Wi-Fi credentials in `main/net_cfg.h` or other source files.

## DX alerts

![Alert setup](images/alert_setup.png)

Open **SETUP > ALERT SETUP** to configure a comma-separated watch list and enable or disable **PREFIX WATCH** and **DX EXPEDITIONS**.

Use **ALARM SOUND** to adjust volume and duration, test the sound or stop an active alarm. Alerts apply to matching incoming spots even when those spots are hidden by the display filters. Repeat alerts for the same callsign and band are suppressed for approximately 15 minutes.

## NG3K DX expedition list

![DX expedition list](images/exp_list.png)

The firmware retrieves expedition callsigns from the NG3K ADXO website after Wi-Fi and time synchronization are available. Successful downloads are refreshed approximately every six hours; failed downloads are retried approximately every five minutes.

Open **SETUP > DX EXPEDITION LIST** to browse the downloaded callsigns or select **UPDATE NOW** to request a manual refresh. **DEVICE INFO** shows the last successful update time in UTC.

The list can include upcoming expeditions; the current parser does not filter entries by expedition start and end dates.

## Screensaver

Use **SETUP > SCREEN OFF** to select OFF, 30 seconds, 1, 2, 5 or 10 minutes. The screen turns off after the selected inactivity period while cluster reception and audible alerts continue. Touch the screen to wake it. The setting is stored in NVS.

## Device information and reset

**DEVICE INFO** displays the firmware version, IP address, Wi-Fi signal strength, uptime, callsign, locator and NG3K update status.

**FACTORY RESET** clears the saved application settings after confirmation and restarts the device.

## Firmware releases

See the [GitHub Releases page](https://github.com/9a3zi/M5-DXCLUSTER/releases) for published firmware packages when available. Until a binary package is published, build and flash from source using the instructions above.

## Version history

| Version | Changes |
| --- | --- |
| V0.1 | Initial standalone DX Cluster monitor |
| V0.2 | Custom prefix watch and NG3K expedition alerts |
| V0.3 | Improved watch-list editing and configurable audible alarms |
| V0.4 | Touchscreen Wi-Fi and cluster configuration with persistent settings |
| V0.5 | QTH locator, device information, factory reset, NG3K list and manual refresh, startup animation and screensaver |

## License and credits

See [LICENSE](LICENSE) for the project license. Third-party components remain subject to their respective licenses.

- M5Stack — Tab5 hardware and board support.
- Espressif — ESP-IDF.
- NG3K — Amateur Radio DX Operations (ADXO) information.

**Author: 9A3ZI — Croatia**

73!
