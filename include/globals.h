#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>

#define SERIAL_SPEED 115200

const bool verbose = true;

// Default I/O pins, can be changed in UI (see Pins.h for allowed pins)
const uint8_t default_wifi_led_pin = 19;        // LED
const uint8_t default_multi_button_pin = 32;    // Push button
const uint8_t default_sda_pin = 21;             // I2C data (ADS1115, SSD1306)
const uint8_t default_scl_pin = 22;             // I2C clock (ADS1115, SSD1306)

// Default rotation pins { CCW (left), CW (right) }
const uint8_t default_rot_pins[2] = {33, 25};   // { Mini-DIN pin 2, Mini-DIN pin 1 }
const uint8_t default_speed_pin = 26;           // Mini-DIN pin 3, must be a DAC pin (25, 26)

// Default elevation rotation pins { DOWN, UP }, only used if the elevation rotor is enabled.
const uint8_t default_el_pins[2] = {16, 17};
// Elevation speed voltage, must be a DAC pin. Both DAC pins are in use by default,
// so it is off (PIN_NONE) and elevation speed is controlled via PWM only.
// GPIO 25 can be used after moving the azimuth CW output to another pin.
const uint8_t PIN_NONE = 0xff;
const uint8_t default_el_speed_pin = PIN_NONE;

// I/O pins in use, set once by Pins::init() at boot
extern uint8_t wifi_led_pin;
extern uint8_t multi_button_pin;
extern uint8_t rot_pins[2];             // { CCW (left), CW (right) }
extern uint8_t speed_pin;
extern uint8_t el_pins[2];              // { DOWN, UP }
extern uint8_t el_speed_pin;            // PIN_NONE: no speed voltage
extern uint8_t sda_pin;
extern uint8_t scl_pin;

// PWM speed control on rotation pins (optional, see UI settings)
const uint32_t rot_pwm_freq = 1000;     // Default PWM frequency in Hz, can be changed in UI
const uint32_t rot_pwm_freq_min = 5;    // Lowest allowed PWM frequency in Hz
const uint32_t rot_pwm_freq_max = 20000;    // Highest allowed PWM frequency in Hz
const uint32_t rot_reverse_delay = 1000;      // Default min. pause in ms before reversing direction, can be changed in UI
const uint32_t rot_reverse_delay_max = 30000; // Highest allowed reverse delay in ms
// Rotation range in degrees, can be changed in UI. Everything below 0° and above 360° is overlap.
// E.g. a rotor with 380° physical range, calibrated to the middle: -10° to 370°.
const int16_t rot_min_angle = 0;            // Default min. rotation angle (start of the range)
const int16_t rot_min_angle_min = -180;     // Lowest allowed min. rotation angle
const int16_t rot_min_angle_max = 0;        // Highest allowed min. rotation angle
const int16_t rot_max_angle = 450;          // Default max. rotation angle (end of the range)
const int16_t rot_max_angle_min = 360;      // Lowest allowed max. rotation angle
const int16_t rot_max_angle_max = 540;      // Highest allowed max. rotation angle
// Elevation rotor (optional second axis), disabled by default
const uint8_t el_adc_channel = 1;           // Default ADS1115 input for the elevation voltage (A0 is azimuth)
const uint8_t el_adc_channel_min = 1;
const uint8_t el_adc_channel_max = 3;
const int16_t el_min_angle = 0;             // Default min. elevation (start of the range)
const int16_t el_min_angle_min = -90;       // Lowest allowed min. elevation
const int16_t el_min_angle_max = 0;         // Highest allowed min. elevation
const int16_t el_max_angle = 90;            // Default max. elevation (end of the range)
const int16_t el_max_angle_min = 45;        // Lowest allowed max. elevation
const int16_t el_max_angle_max = 180;       // Highest allowed max. elevation (flip-over rotors)
const uint8_t rot_pwm_min_duty = 20;    // Duty cycle (%) at lowest speed, must be enough to keep the rotor moving

// AP mode server config
const bool use_custom_ip = true;
const int ip[4] = {192, 168, 4, 1};         // AP mode custom IP
const String ip_url = "http://192.168.4.1"; // AP mode custom IP-URL
const char ap_ssid_name[] = "RotorControl"; // AP mode SSID

// Defaults for settings that can be changed in the web UI
const char default_hostname[] = "rotor";    // DHCP/DNS and mDNS hostname
const char default_firmware_url[] = "https://www.wraase.de/rotorcontrol/firmwares.json";

// STATION mode default server config
const uint16_t sta_default_port = 80;
const String sta_default_user = "rotor";
const String sta_default_pw = "password";

// *********
// Externals
// *********
extern bool multi_btn_pressed;
extern bool scan_now;
extern bool is_reconnecting;
extern bool in_station_mode;
extern bool has_screen;
extern bool use_screen;
extern String esp_id;
extern const String version;

#endif //GLOBALS_H
