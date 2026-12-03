M5-DXCLUSTER V0.1 / ESP-IDF 5.4.4 / ESP32-P4
1. Edit main/net_cfg.h: WiFi SSID/password, callsign, cluster host/port, watch list.
2. Open ESP-IDF terminal in project folder. Run idf.py build, then idf.py -p COMxx flash monitor.
3. Display uses BSP auto detection (ILI9881C/ST7123). ST7121 dependency exists in original BSP but its driver is NOT integrated; new ST7121 hardware may need a BSP update.
4. Touch band and mode buttons to filter display; OTHER means mode not recognized in comment. WATCH ONLY filters watch matches. Alarm applies to all watched spots regardless of display filter; repeat suppression 15 minutes per call/band (64 entries). PREV/NEXT pages; LIVE newest. RAM history 200 spots. No SD required.
5. Cluster endpoint is configurable; not verified live. Login uses callsign, no password. No ADIF, DXCC, Telegram, web setup or CAT yet. WiFi credentials intentionally not copied. No firmware build performed here.
