![RotorControl - ESP32 based remote rotator controller](assets/title.png)

# RotorControl
**RotorControl** is an ESP32 based project, designed to remotely control **Yaesu G-800/1000/2800** rotators from any device using a browser. The control unit of the aformentioned Yaesu rotators has an external control plug at the back. This Mini-DIN plug allows other devices to read out the rotor position and to start and stop rotations. In this project we use an ESP32 to connect to the control unit via this plug and to steer the rotator. It also connects to a local WiFi network and hosts a [Vue.js](https://vuejs.org/) based web interface, which can be accessed by any modern browser.

### Features:
- Remotely control rotator from a modern browser.  
- Support for multiple users to control the same rotor.
  - Users can temporarily lock the rotor for others.  
- Position lock that blocks every rotation, e.g. while the mast is lowered (see [Position Lock](#position-lock)).
- Modern, easy-to-use user interface with:
  - Language support in English and German.
  - Multiple color themes for personalization.  
  - Customizable heading dial.  
- Intuitive "point-and-shoot" mode: simply tap on the dial to rotate to the desired position.  
- Save up to 10 favorite positions with customizable names for quick access.  
- Use the arrow keys on your keyboard for precise manual control of the rotor.  
- Smooth acceleration and deceleration.
- Use overlap area to optimize rotation path.
- Configurable rotation range: start -180° to 0°, end 360° to 540°, default 0° to 450° (e.g. -10° to 370° for a 380° rotor calibrated to the middle).
- Support for a mini display (SSD1306).
- Optional second rotor for the elevation (see [Elevation Rotor](#elevation-rotor)), disabled and hidden by default.

### User Interface
![RotorControl main page while rotating to a target](assets/ui-main.png)

<table>
  <tr>
    <td width="34%"><img src="assets/ui-mobile.png" alt="Main page on a phone"></td>
    <td><img src="assets/ui-main-elevation.png" alt="Main page with the optional elevation rotor"></td>
  </tr>
  <tr>
    <td align="center">Phone</td>
    <td align="center">With the optional elevation rotor</td>
  </tr>
</table>

<table>
  <tr>
    <td><img src="assets/ui-settings-system.png" alt="Settings: system, hardware status and I/O pins"></td>
    <td><img src="assets/ui-settings-calibration.png" alt="Settings: positional voltage, voltage divider and calibration"></td>
  </tr>
  <tr>
    <td align="center">Settings: hardware status, I/O pins, hostname</td>
    <td align="center">Settings: positional voltage, voltage divider, calibration</td>
  </tr>
</table>

## Table of Contents
* [Hardware](#hardware)
  + [Wiring](#wiring)
  + [Pin Configuration](#pin-configuration)
* [Build & Flash Firmware](#build-flash-firmware)
  + [Step 1 (UI)](#step-1-ui)
  + [Step 2 (Firmware)](#step-2-firmware)
  + [Step 3 (Filesystem)](#step-3-filesystem)
* [Serial Monitor](#serial-monitor)
* [Initial Setup](#initial-setup)
  + [Connect to WiFi Network](#connect-to-wifi-network)
  + [Open UI](#open-ui)
* [Calibration](#calibration)
  + [Voltage Divider](#voltage-divider)
* [Elevation Rotor](#elevation-rotor)
* [Users & Roles](#users--roles)
* [Reverse Proxy](#reverse-proxy)
* [MQTT](#mqtt)
* [Hamlib rotctld](#hamlib-rotctld)
* [Security](#security)


## Hardware
To build your own RotorControl device, you need the following components:

- **ESP32** development board with 4MB flash memory (WROOM 32, NodeMCU, DevKitC V4). [[↗]](https://www.az-delivery.de/en/products/esp-32-dev-kit-c-v4)
- **ADS1115** 16 bit ADC module. [[↗]](https://www.az-delivery.de/en/products/analog-digitalwandler-ads1115-mit-i2c-interface?_pos=1&_sid=02f9dc370&_ss=r)
- Voltage divider and **TVS diode** for the position voltage, and optionally a 100 nF capacitor at the ADC input. Values depend on the wiring (see [Position input](#position-input)): R1 = 22 kΩ, R2 = 33 kΩ and SMAJ6.5A for a control unit (0 to 5 V), R1 = 100 kΩ, R2 = 35 kΩ (firmware default) and SMAJ13A for a directly connected rotor (up to 12 V).
- Only with a control unit: three **TVS / ESD diodes** (e.g. PESD3V3S1UL) and three 470 Ω resistors to protect the CW, CCW and speed lines (two more of each for an elevation control unit).
- Only when the rotor is connected directly, without its control unit (see [Wiring](#wiring)): a **4-channel SSR module** with low-level trigger at 3.3 V whose outputs switch the 24 to 28 V AC motor, a transformer for the motor voltage and a stable DC supply (e.g. 12 V) for the rotor's potentiometer.
- One **LED** with a corresponding resistor.
- One **push button**.
- **6-pin MINI-Din** cable and a corresponding plug or socket. [[↗]](https://www.reichelt.com/de/en/shop/product/build-in_mini-din_jack_6-pin-235714?country=de&CCTYPE=private&LANGUAGE=en#closemodal)
- SSD1306 OLED display **(optional)**, 0.96" with 128x64 pixels. [[↗]](https://www.az-delivery.de/en/products/0-96zolldisplay?_pos=1&_sid=6660f1687&_ss=r)

The links are only suggestions; various suppliers offer these parts.

### Wiring
RotorControl can be wired in two ways. In both, the position voltage reaches the ADS1115 through the TVS diode D1 and the voltage divider R1 / R2, and the GPIO outputs for the rotation are active low.

#### Scenario A: via the rotor control unit
The ESP32 is connected to the external control socket (6-pin Mini-DIN) of the rotor's control unit. All lines are DC, so no SSR is needed.

![Wiring via the rotor control unit: ESP32 GPIOs directly on the Mini-DIN socket, ADS1115 with TVS diode and voltage divider](assets/wiring-controller.svg)

- **Rotation:** GPIO 16 (CW) and 17 (CCW) are connected to Mini-DIN pins 1 and 2. The control unit turns the rotor while a pin is pulled to GND.
- **Speed:** GPIO 26 (DAC) is connected to Mini-DIN pin 3.
- **Line protection:** each of these three lines has a 470 Ω resistor in series and a 3.3 V TVS / ESD diode (D2 to D4, e.g. PESD3V3S1UL) from the ESP32 side of the resistor to GND. The diode clamps surges and ESD from the cable before they reach the GPIO, the resistor limits the current through it. If the control unit pulls its lines up to more than 3.3 V, the pair also keeps that voltage away from the GPIOs. The resistor doesn't matter for the function: the control inputs and the speed input draw very little current.
- **Position:** Mini-DIN pin 4 (0 to 5 V) goes through D1 (SMAJ6.5A) and the divider R1 = 22 kΩ / R2 = 33 kΩ to ADS1115 A0, see [Position input](#position-input). Enter these values under `Settings > Calibration > Voltage Divider`, they differ from the firmware default.
- **Elevation (optional):** GPIO 18 (down) and 23 (up) go to the elevation control unit in the same way, with the same protection. Its position voltage goes to ADS1115 A1 through its own TVS diode and divider.
- **Ground:** ESP32 GND, ADS1115 GND and Mini-DIN pin 5 are connected.

#### Scenario B: rotor connected directly
Without a control unit, RotorControl switches the rotor's motor itself. The motor runs on 24 to 28 V AC and has two coils (CW and CCW) with a common line, so a 4-channel SSR module switches the AC to one of the coils.

![Wiring with the rotor connected directly: SSR module switching the AC motor, transformer, 12 V for the potentiometer, ADS1115 with TVS diode and voltage divider](assets/wiring-direct.svg)

- **SSR module:** GPIO 16 (CW) and 17 (CCW) drive IN1 and IN2, GPIO 18 and 23 drive IN3 and IN4 for an optional elevation motor. The module must turn on at a low input, so power its input side from 3V3: then a high GPIO level turns the channel off completely.
- **Motor:** one end of the transformer's 24 to 28 V AC secondary goes to the motor's common line, the other end to CH1 and CH2. CH1 switches it to the CW coil, CH2 to the CCW coil. If the original control unit has a motor capacitor between the CW and CCW coils, it is needed here too. The firmware never turns on both directions at once and waits the reverse delay before reversing.
- **SSR rating:** choose the SSRs for the motor current, including the start-up current. The AC side is isolated by the SSRs and has no connection to the ESP32's GND, the GPIOs only drive the SSR inputs on the board and need no extra protection.
- **Position:** the rotor's potentiometer needs a stable DC voltage across it, e.g. 12 V (any drift moves the reading, calibrate with the same supply). Its wiper goes through D1 (SMAJ13A) and the divider R1 = 100 kΩ / R2 = 35 kΩ (firmware default) to ADS1115 A0, see [Position input](#position-input). The GND of this supply is connected to the ESP32's GND.
- **Speed:** the motor can only be switched on and off. GPIO 26 stays unused and PWM must be disabled.

#### Position input
D1 sits before the voltage divider, from the position line to GND. Its stand-off voltage is just above the highest position voltage, so it doesn't affect the reading, but clamps surges and ESD from the rotor cable. The divider scales the highest position voltage to about 3 V at A0 (the ADS1115 measures up to 4.096 V, but its inputs must stay below VDD + 0.3 V). During a surge R1 limits the current into the ADS1115 to well under 1 mA, even at D1's clamping voltage.

| Wiring | Position voltage | D1 | R1 | R2 | At A0 |
|---|---|---|---|---|---|
| A: control unit | 0 to 5 V | SMAJ6.5A (6.5 V stand-off) | 22 kΩ | 33 kΩ | 0 to 3.0 V |
| B: rotor directly | 0 to 12 V | SMAJ13A (13 V stand-off) | 100 kΩ | 35 kΩ | 0 to 3.1 V |

- **C1** (100 nF, optional) filters noise at the ADC input.
- **ADS1115:** VDD to 3V3, ADDR to GND (address 0x48), SCL to GPIO 22, SDA to GPIO 21. An optional SSD1306 display shares the I²C bus.

### Pin Configuration
The project uses the following pin configuration. The pins can be changed in the UI under **Settings > System > I/O Pins** (applied after a reboot). The defaults are defined in `include/globals.h`.
| Hardware Pin | ESP Pin | Description / Function |
| ------------ | ------- | ----------- |
| LED $+$ | ESP Pin 19 | Status LED |
| Push Button | ESP Pin 32 & GND |Used to reset WiFi & toggle display. |
| ADS1115 SCL | ESP Pin 22 | ADC I²C Serial Clock |
| ADS1115 SDA | ESP Pin 21 | ADC I²C Serial Data |
| ADS1115 A0/C0  | Voltage divider $V_\mathrm{out}$ | ADC input, must not exceed 3.3 V (about 3 V with the dividers in [Position input](#position-input)) |
| SSD1306 SCL | ESP Pin 22 | Display I²C Serial Clock |
| SSD1306 SDA | ESP Pin 21 | Display I²C Serial Data |
| Ext. control Mini-DIN Pin 1 | ESP Pin 16 via 470 Ω | Rotate CW (active low). Direct rotor connection: SSR CH1 |
| Ext. control Mini-DIN Pin 2 | ESP Pin 17 via 470 Ω | Rotate CCW (active low). Direct rotor connection: SSR CH2 |
| Ext. control Mini-DIN Pin 3 | ESP Pin 26 (DAC) via 470 Ω | Speed control:<br>Control unit accepts 0 to 5V.<br>ESP DAC delivers 0 to 3.3 V. |
| Ext. control Mini-DIN Pin 4 | TVS diode and voltage divider $V_\mathrm{in}$ | Positional voltage:<br> Control unit outputs 0 to 5 V. |
| Ext. control Mini-DIN Pin 5 | GND  | Ground |
| Ext. control Mini-DIN Pin 6 | N/C  | - |
| Elevation down | ESP Pin 18 | Optional elevation rotor, only used if enabled |
| Elevation up | ESP Pin 23 | Optional elevation rotor, only used if enabled |
| Elevation speed | none | Optional, DAC pin. GPIO 25 is free by default and can be used |
| ADS1115 A1/C1 | Voltage divider $V_\mathrm{out}$ | Elevation position voltage (A1 to A3 selectable), must not exceed 3.3 V |

> [!CAUTION]
> Directly connecting Mini-DIN Pin 4 from the control unit's external control socket to any GPIO pin on the ESP32 or to an ADS1115 channel without a voltage divider will cause damage to these components!

> [!NOTE]
> The control unit requires a control voltage from 0-5 V to adjust the rotor's speed. In this setup, we use the integrated DAC of the ESP32 to generate the control-voltage. However, since the DAC is limited to 3.3V, the maximum achievable speed with RotorControl is limited to approximately 60% of full speed.



## Build & Flash Firmware
### Step 1 (UI)
Before compiling the firmware, you must first build the Vue.js web UI. Detailed instructions for this process can be found in the [vue-app/README](./vue-app/README.md). Follow the steps there to prepare the UI for deployment.

### Step 2 (Firmware)
RotorControl is developed using the [PlatformIO](https://platformio.org/) IDE on VSCode.\
Use the **Upload** task in PlatformIO to build and upload the firmware to the ESP.

>[!TIP]
> Adding `-D DEMO_MODE=1` to the `build_flags` section in `platformio.ini` compiles the firmware in a mode, where the commands for remotely disconnecting the ESP32 from WiFi and for performing OTA firmware updates are disabled.

### Step 3 (Filesystem)
RotorControl uses a LittleFS filesystem to store favorites and the setup page.\
Use the **Upload Filesystem Image** task in PlatformIO to build and upload the filesystem.



## Serial Monitor
RotorControl offers an extensive log output over a serial connection. Connect to the ESP with a baud rate of 115200 to monitor the device.


## Initial Setup
Upon first launch, RotorControl will boot into **setup mode**. In this mode, the ESP creates its own WiFi network called `RotorControl-XXXXXXXXXXXX`. When RotorControl is in **setup mode**, the LED lights up continously.

To set up RotorControl, connect your phone or laptop to that network and open a browser. Navigate to either `rotor.local` or `192.168.4.1`. In the interface that appears, you can first:
- set the admin user and password that is required to connect to the RotorControl UI. Leave the password empty to keep the current one. "Zurücksetzen" resets the port and all users to the default admin (`rotor` / `password`).
- optionally, change the port, under which RotorControl can be reached.

> [!TIP]
> Having an SSD1306 display connected can simplify the setup process by providing easy access to information, such as the device's status and IP address.

### Connect to WiFi Network
In **setup mode**, the ESP continously scans for available WiFi networks in the area. From the displayed list, select the network you want your ESP to connect to, enter the network password, and click on "Verbinden". If your desired network is not visible, wait a few seconds and refresh the page.

> [!IMPORTANT]
> The ESP32 only supports 2.4 GHz WiFi and RotorControl only supports IPv4.

Once you initiate the connection, the ESP switches to the default operating mode and attempts to connect to the selected WiFi network. The LED indicates the status of the network connection:

| LED | RotorControl Status |
| --- | ------------------- |
| ON  | **Setup mode**, WiFi not connected |
| OFF | **Default mode**, WiFi connected |
| Blinking, every 6 s | Trying to connect to WiFi |

If the LED continues blinking, it indicates a connection failure, likely due to an incorrect password.
To reset RotorControl to **setup mode**, press and hold the push button for a few seconds. The LED will blink rapidly four times to confirm the reset.

### Open UI
Once the ESP is succesfully connected, you can begin using RotorControl and access the user interface. To do so, open a browser on any device connected to the same network as the ESP and navigate to `rotor.local`. If you changed the default port, use `rotor.local:[port]` instead, replacing `[port]` with the specific port number you configured.

The hostname (default `rotor`) is used for both DHCP/DNS and mDNS. It can be changed under `Settings > System > Hostname` and takes effect after a reboot.

### Connection problems
If the controller is sometimes unreachable, `Settings > System` shows why:
- **Network:** signal strength, access point, number of connection drops, and time, duration and reason of the last one. Below about -75 dBm, expect lost packets.
- **Reboot:** reason of the last restart (e.g. supply voltage too low, crash, WiFi not reconnected) and the longest delay in the main loop.

A lost connection is restored automatically. After 3 s without WiFi a running rotation is stopped, after 5 min RotorControl restarts.

## Calibration
To ensure RotorControl displays the correct rotor position, calibration is required.
To calibrate, go to `Settings > Calibration > Rotor Calibration` and choose either the guided, or manual calibration process. Before, ensure the physical control unit of the rotator is calibrated, too.

The calibration voltages are the voltages measured at the ADC input (after the voltage divider).

### Voltage Divider
The rotor's position voltage is fed to the ADS1115 through a voltage divider: `Rotor -- R1 -- ADC input -- R2 -- GND`.
`Settings > Calibration > Positional Voltage` shows both the voltage at the ADC input and the voltage at the rotor connector, calculated as `U_rotor = U_adc * (R1 + R2) / R2`.
Enter your resistor values under `Settings > Calibration > Voltage Divider` (default: R1 = 100 kΩ, R2 = 35 kΩ). They only affect the displayed rotor voltage, not the calibration.

## Elevation Rotor
A second rotor for the elevation can be added, e.g. a Yaesu G-550 or the elevation part of a G-5500. It is disabled by default: while it is off, no elevation control, setting, calibration or pin is shown, and its GPIO pins and ADC input are not touched.

Enable it under `Settings > Features > Elevation Rotor` and choose the ADS1115 input of its position voltage (default A1, A0 is the azimuth). Its pins (default GPIO 18 down, GPIO 23 up, both active low like the azimuth outputs) are set under `Settings > System > I/O Pins`. The elevation speed can be controlled by PWM on the up/down outputs, or by a voltage on a DAC pin if one is free (GPIO 25 by default).

The elevation rotor has its own rotation range (default 0° to 90°, start -90° to 0°, end 45° to 180° for rotors that flip over), reverse delay, PWM setting and frequency, calibration and voltage divider (`Settings > Calibration > Elevation`). Smooth acceleration applies to both rotors. The main page shows an elevation gauge with up/down buttons (or Page Up / Page Down), a target input and, with a speed output, a speed slider. Favorites can store an elevation, too.

## Position Lock
The `Position Lock` switch on the main page protects the rotor from turning, e.g. while the mast is lowered. Locking stops both rotors and blocks every rotation on the controller itself, no matter where the command comes from: web UI, MQTT or rotctld. Stop commands keep working. The state is stored on the device, so the rotor stays locked after a restart or power loss until the lock is released in the web UI. Any user with the role *Rotate* or *Admin* can lock and release it.

While locked, the compass and the display (`LK`) show it, MQTT reports `positionLocked` in `<base>/state`, and rotctld answers movement commands with `RPRT -22` (access denied). The lock only covers this controller: the buttons of the rotator's own control unit still work.

## Users & Roles
Several users can log in to the UI, each with one role:

| Role | Can do |
|---|---|
| View only | See the rotor position and state. |
| Rotate | Everything of *View only*, plus control the rotor (manual and automatic rotation, speed, favorites, lock, position lock) and the local UI and feature settings. |
| Admin | Everything, incl. system settings, calibration, I/O pins, MQTT, rotctld, user management, reboot, disconnect and firmware updates. |

Admins manage users under `Settings > Users` (up to 8 users). The controller enforces the roles on every HTTP route and on every WebSocket message, the UI only hides what a role can't use. The last admin can't be deleted or demoted.

- Login uses HTTP Basic auth, the browser asks for it. Use the user name in the header to log out or switch the user.
- Passwords are stored as salted PBKDF2-HMAC-SHA256 hashes, never in plain text.
- The WebSocket is authenticated with a single-use token from `authenticate`, passed as `ws?token=...`. Unauthenticated WebSocket connections are refused.
- After an update from a version with a single login, that login becomes the first admin. Lost the admin password? Start the setup mode and use "Zurücksetzen" there.
- Changing a user's password or role, or deleting the user, closes that user's open connections. Their browser logs in again.

## Reverse Proxy
The UI uses relative URLs only, so it can be served behind a reverse proxy, also under a sub-path. The WebSocket uses `wss://` when the page is loaded via `https://`.
The proxy must strip the sub-path and pass WebSocket upgrades through. Example for nginx, serving RotorControl at `https://example.org/rotor/`:

```nginx
location = /rotor {
    return 301 /rotor/;
}

location /rotor/ {
    proxy_pass http://rotor.local/;          # trailing slash strips /rotor/
    proxy_http_version 1.1;
    proxy_set_header Upgrade $http_upgrade;  # WebSocket at /rotor/ws
    proxy_set_header Connection "upgrade";
    proxy_set_header Host $host;
    proxy_read_timeout 1h;
    client_max_body_size 2m;                 # firmware upload
}
```

Routes in the UI use the URL hash (e.g. `/rotor/#/settings/system`). Old links like `/settings/system` are converted automatically.

## MQTT
RotorControl can publish its state to an MQTT broker and be controlled through it. Configure it under `Settings > System > MQTT`: broker host, port (default 1883), optional user and password, and a base topic (default `rotorcontrol/<hostname>`). Changes are applied immediately, the card shows whether the broker is connected. The connection is plain TCP (no TLS). Settings are stored on the device and travel over the WebSocket, so they work behind the reverse proxy as well; the password is never sent back to the UI.

| Topic | Direction | Payload |
|---|---|---|
| `<base>/status` | out, retained | `online` / `offline` (last will) |
| `<base>/state` | out, retained | JSON: `angle`, `rotation` (-1/0/1), `direction` (`ccw`/`stop`/`cw`), `autoRotating`, `target`, `speed`, `currentSpeed`, `angularSpeed`, `positionLocked`, `adcVolts`, `rotorVolts`, `adcOk`, `screenOk`, `rssi`, `uptime`, `version` |
| `<base>/angle` | out, retained | angle in degrees, e.g. `182.4` |
| `<base>/cmd` | in | JSON like the UI: `{"target": 180}`, `{"target": 10, "useOverlap": false, "useSmoothSpeed": false}`, `{"rotation": 1}`, `{"rotation": 0}`, `{"speed": 60}` |
| `<base>/set/target` | in | angle in degrees within the rotation range (default 0 to 450) |
| `<base>/set/rotate` | in | `cw`, `ccw` or `stop` |
| `<base>/set/speed` | in | max speed in %, 0 to 100 |
| `<base>/set/stop` | in | any payload stops the rotor (both rotors) |
| `<base>/elevation` | out, retained | elevation in degrees, only with elevation rotor |
| `<base>/set/elevation` | in | elevation in degrees within the elevation range |
| `<base>/set/elrotate` | in | `up`, `down` or `stop` |
| `<base>/set/elspeed` | in | max elevation speed in %, 0 to 100 |

With the elevation rotor enabled, `<base>/state` also contains `elEnabled`, `elevation`, `elRotation`, `elDirection` (`down`/`stop`/`up`), `elAutoRotating`, `elTarget`, `elSpeed`, `elCurrentSpeed`, `elAngularSpeed`, `elAdcVolts` and `elRotorVolts`, and `<base>/cmd` accepts `{"elevation": 30}`, `{"elRotation": 1}` and `{"elSpeed": 50}`.

State is published on change (angle ≥ 0.5°, rotation, target or speed) at most 4 times per second, and at least every 30 s. A manual rotation (`cw`/`ccw`) started via MQTT is stopped when the broker connection is lost. The UI lock and the UI user roles do not apply to MQTT commands: anyone who can publish to the command topics can control the rotor, so restrict them with the broker's own access control.

Example: `mosquitto_pub -h broker -t rotorcontrol/rotor/set/target -m 225`

## Hamlib rotctld
RotorControl can act as a Hamlib `rotctld` server, so programs that talk to rotctld over the network (gpredict, PstRotator, rotctl, ...) can control the rotor. In Hamlib this is rotator model 2 (NET rotctl), e.g. `rotctl -m 2 -r rotor.local:4533`. Enable it under `Settings > System > Hamlib rotctld`: TCP port (default 4533), whether clients may control the rotor or only read position and status, and the park azimuth. Changes are applied immediately, the card shows the number of connected clients (up to 4; when all slots are in use, the client idle the longest is dropped).

| Command | Long form | Function |
|---|---|---|
| `P az el` | `\set_pos` | Rotate to an azimuth within the rotation range (default 0 to 450; -180 to 0 is mapped to 180 to 360 if it is below the range) and, with elevation rotor, to the elevation (otherwise it is ignored). Uses the overlap region and smooth speed like the UI. |
| `p` | `\get_pos` | Current azimuth and elevation (0 without elevation rotor) |
| `S` | `\stop` | Stop the rotor (also allowed without control permission) |
| `K` | `\park` | Rotate to the park azimuth (and park elevation) |
| `M dir speed` | `\move` | Manual rotation: `8`/`LEFT`/`CCW` or `16`/`RIGHT`/`CW`, with elevation rotor also `2`/`UP`, `4`/`DOWN` and the combinations (`UP_LEFT`, ...). Speed 1 to 100 sets the max speed, -1 keeps it. |
| `R n` | `\reset` | Stops the rotor |
| `_` | `\get_info` | Model and firmware version |
| `s` | `\get_status` | Status flags (`MOVING MOVING_AZ MOVING_LEFT`/`MOVING_RIGHT`, `MOVING_EL MOVING_UP`/`MOVING_DOWN`) |
| | `\dump_state` | Protocol version 1 and limits (`min_az` / `max_az` = rotation range, default 0 / 450, `rot_type=Az`; with elevation rotor `min_el` / `max_el` = elevation range and `rot_type=AzEl`) |
| `q` | | Close the connection |

The extended response protocol (`+p`, `;p`, ...) is supported. A manual rotation started with `M` is stopped when its client disconnects. Like MQTT, rotctld has no login and the UI lock does not apply: anyone who can reach the port can control the rotor, so keep it in your local network or VPN.

## Security
While RotorControl can be used to control a rotator over the internet, it is strongly recommended to do so only via a VPN connection to your network!

RotorControl itself serves plain HTTP. Logins use HTTP Basic auth, so the password is readable on the network unless the UI is served via `https://` through a reverse proxy (see [Reverse Proxy](#reverse-proxy)). The WebSocket requires a login since user roles were added, but don't expose RotorControl to the public internet without HTTPS.
