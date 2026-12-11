# Spotify_HUB75_Matrix

An ESP32-powered display that shows the album artwork of the currently playing Spotify track on a 64 × 64 RGB LED matrix. The project includes the firmware, a local setup utility, a KiCad carrier board, and a parametric 3D-printable rear enclosure.

The ESP32 fetches playback information over Wi-Fi. Once configured, it runs independently of the computer used to set it up. Audio playback stays on the Spotify device you already use.

## Display modes

- **Full-screen album cover.** Square covers use all 4,096 pixels. The firmware preserves the aspect ratio of other artwork and averages nearby pixels when downscaling. The display has no logo or text overlay in this mode.
- **Rotating album disc.** The cover fills a circular disc with a center hole. The rotation can be paused. Spotify has specific rules on displaying and modifying artwork. Review those rules before distributing or deploying the integration. The full-screen mode displays the entire cover. [Spotify design guidelines](https://developer.spotify.com/personal/documentation/design)
- **Offline disc.** A procedural CD with grooves and colored reflections runs without a network or a Spotify account. The same renderer runs on a desktop, completes a rotation in ten seconds, and targets 25 fps on the ESP32.
- **Diagnostics.** RGBW color bars and a grid with colored corner markers help check the panel pinout and scan configuration.

The firmware checks playback about every five seconds when Spotify reports a track and about every ten seconds when idle. It downloads new artwork when the artwork URL changes, backs off after failures, and observes Spotify's retry delay when rate-limited. Network requests run in a separate ESP32 task. Once Wi-Fi is connected, the serial monitor prints the address of a local status page that can show the original cover and a link to the album. Use that page on a trusted local network.

## Hardware

| Part | Reference setup |
| --- | --- |
| Controller | 30-pin ESP32 DevKit with USB-C and CH340C. PlatformIO target board is `esp32doit-devkit-v1`. |
| Display | One 64 × 64 indoor P3 RGB HUB75 panel. The firmware targets a 1/32-scan panel with A–E row address inputs. |
| Carrier | Rev. 0.2 PD, a 76.2 × 63.5 mm two-layer board with four M3 mounting holes, an ESP32 antenna cutout, and two 8-channel 5 V logic buffers. |
| Power | Regulated 5 V at the carrier. The external USB-C PD module is designed around a **5 V / 5 A contract** for up to **4 A total load**. Verify the contract with the specific supply, cable, and module before connecting the display. |
| Enclosure | Parametric rear shell for a 192 × 192 mm panel. Its current nominal depth is 29 mm. Measure the panel's threaded inserts and clearance with the cables connected before exporting a final STL. |

Open the [Rev. 0.2 KiCad project](hardware/usb-c/Spotify_Matrix_Carrier.kicad_pro) for the current design. The folder also contains the [prototype Gerbers and drill files](hardware/usb-c/Spotify_Matrix_Rev02_Prototyp.zip), [bill of materials](hardware/usb-c/BOM_Rev02.csv), [wiring notes](hardware/usb-c/Anschluss_Rev02.md), [1:1 fit check](hardware/usb-c/Passprobe_Rev02.pdf), and [OpenSCAD enclosure](hardware/usb-c/Rueckabdeckung_Rev02.scad). Supplier import lists are available for [Reichelt](hardware/usb-c/Reichelt_Rev02.csv) and [TME](hardware/usb-c/TME_Rev02.csv). The USB-C PD module is sourced separately. The earlier screw-terminal design is in [hardware/kicad](hardware/kicad/).

### Carrier connections

| Connector or pads | Function |
| --- | --- |
| J1 / PD IN | Regulated 5 V and GND from the external PD module |
| J2 / HUB75 | Signals and common ground to the panel's **IN** connector |
| J3 / PANEL | Separate 5 V and GND feed to the panel's power input |
| J6 / ESP USB | 5 V and GND to the DevKit's USB-C connector through an internal power lead |

Pin 1 of each two-wire power connection is the square **5 V** pad. Verify polarity with a meter before powering up. C1 is an optional bulk capacitor footprint and is left unpopulated for the initial build. Populate both 100 nF decoupling capacitors, C2 and C3. The board supports two `SN74AHCT245N` buffers. The Reichelt BOM uses pin-compatible `74HCT245` parts in DIP-20, which have a slower response and should be checked for clean display operation on the assembled prototype.

### HUB75 signal map

The assignments below match [the firmware configuration](include/hardware_config.h) and the KiCad carrier. Check the connector orientation and pinout against your actual panel. On the panel used in this project, pin 12 carries **D** despite a **GND** marking, and pin 8 carries **E**. With power disconnected, check that pin 12 has no direct continuity to ground before treating it as D.

| HUB75 pin | Signal | ESP32 GPIO |
| ---: | --- | ---: |
| 1 | R1 | 25 |
| 2 | G1 | 26 |
| 3 | B1 | 27 |
| 4 | GND | Common ground |
| 5 | R2 | 14 |
| 6 | G2 | 13 |
| 7 | B2 | 23 |
| 8 | E | 32 |
| 9 | A | 19 |
| 10 | B | 21 |
| 11 | C | 22 |
| 12 | D | 17 |
| 13 | CLK | 18 |
| 14 | LAT / STB | 4 |
| 15 | OE | 33 |
| 16 | GND | Common ground |

## Firmware setup

Use [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html) and Python 3. ESP32 provisioning also uses `pyserial` in the Python environment that runs the setup script. The desktop preview requires a C++17 compiler.

| PlatformIO environment | Purpose |
| --- | --- |
| `native` | Desktop CD preview and renderer unit tests |
| `esp32_probe` | Print chip, flash, and PSRAM information |
| `esp32_matrix_test` | Verify HUB75 wiring with test patterns and the offline CD |
| `esp32_spotify` | Run the Spotify display, offline modes, and serial setup |

1. Connect the ESP32 over a USB data cable. Run `pio device list` and replace `PORT` in the commands with your device's serial port.
2. Upload the offline test first and open the serial monitor. Send `s`, `c`, and `g` to initialize the panel at 10% brightness, check the colors, and verify row addressing.

   ```sh
   pio run -e esp32_matrix_test -t upload --upload-port PORT
   pio device monitor -p PORT -b 115200
   ```

3. Close the serial monitor before flashing or provisioning. To program with the carrier's 5 V supply off, remove the ESP32 from the carrier so it cannot drive unpowered buffers.

### Connect Spotify

1. Create your own Spotify Web API app in the [Spotify Developer Dashboard](https://developer.spotify.com/dashboard). Register `http://127.0.0.1:8888/callback` exactly as the redirect URI. Check the app owner's eligibility and account requirements in the [Spotify Personal API documentation](https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers).
2. Start a track on the account you will authorize. Run `python tools/spotify_setup.py` for a desktop-only check. Enter your own Client ID and approve the read-only `user-read-currently-playing` scope in your browser. The script prints the track and album when playback data is available. You can add `--open-album` to open the album's Spotify page.
3. Flash and provision the ESP32. The script prompts locally for Wi-Fi and Spotify details and sends the configuration over USB.

   ```sh
   pio run -e esp32_spotify -t upload --upload-port PORT
   python tools/spotify_setup.py --esp32 PORT
   pio device monitor -p PORT -b 115200
   ```

4. Connect and power the display, play a song, and send `s` in the monitor. Send `a` for the full cover or `r` for the rotating disc.

| Serial command | Action |
| --- | --- |
| `s` | Start the panel |
| `a` | Show the full-screen Spotify album cover |
| `r` | Show the rotating album disc |
| `d` | Show the offline CD |
| `p` | Pause or resume disc rotation |
| `c` | Show RGBW color bars |
| `g` | Show the diagnostic grid |
| `x` | Clear the screen |

OAuth uses Authorization Code with PKCE. The desktop check keeps tokens in memory. Device setup stores Wi-Fi credentials and Spotify authorization in the ESP32's local NVS. Flash storage on this prototype is unencrypted. Run `python tools/spotify_setup.py --clear-esp32 PORT` to clear the saved setup from NVS. Treat the provisioned board as containing personal credentials. Keep your local configuration, logs, and access tokens out of Git.

### Troubleshooting

- **Upload cannot open the port.** Close all serial monitors, check the USB data cable, and rerun `pio device list`.
- **The panel has missing or repeated rows.** Verify the scan mode, the A–E row lines, and the ribbon cable orientation using the grid test.
- **Spotify returns HTTP 204.** Start a normal track on the account you authorized, then check whether the Web API reports active playback.
- **Artwork is blank or stale.** Check Wi-Fi, the serial log, and whether the current track has artwork. A new download is triggered when the URL changes.

## Desktop preview and tests

```sh
pio run -e native
pio run -e native -t exec --program-arg .pio/cd-preview.bmp --program-arg 2500
pio test -e native
```

The example writes a 64 × 64 BMP preview a quarter turn into the offline animation. The last argument is elapsed time in milliseconds. Use a compiler such as GCC on your `PATH`.

## Prototype status

The matrix diagnostics and Spotify album artwork have been exercised on an ESP32 with a HUB75 panel. The Rev. 0.2 layout passed KiCad's electrical and design rules checks. The assembled carrier still needs a load and temperature test with the selected USB-C PD module. The enclosure still needs the actual panel mounting coordinates and a mechanical fit check.
