#include <Arduino.h>
#include <driver/ledc.h>
#include <soc/gpio_sig_map.h>
#include <esp32-hal-matrix.h>

#include <globals.h>
#include <Rotation.h>
#include <PositionLock.h>
#include <Adafruit_ADS1X15.h>
#include <Timer.h>

#define ADC_ADDRESS 0x48

// Calibration storage version, 2 = calibration voltages are ADC input voltages
#define CAL_PREFS_VERSION 2
// Fixed factor used by calibration storage version 1
#define LEGACY_VOLT_FACTOR 1.5f
// Default voltage divider: Rotor -- 100k -- ADC -- 35k -- GND
#define DEFAULT_DIVIDER_R1 100000.0f
#define DEFAULT_DIVIDER_R2 35000.0f
// Minimum difference between the two calibration points
#define CAL_MIN_VOLT_DIFF 0.001f
#define CAL_MIN_ANGLE_DIFF 0.1f

// PWM (LEDC) config for rotation pins
#define PWM_MODE LEDC_LOW_SPEED_MODE
#define PWM_RESOLUTION LEDC_TIMER_10_BIT
#define PWM_MAX_DUTY (1UL << 10)    // Full duty -> output is constant


namespace Rotor {

    // *****************************
    // Define Rotation class members
    // *****************************

    // Axis configurations
    // ===================

    // Azimuth: { CCW, CW }, PREFS names of the versions before the elevation rotor
    const AxisConfig azimuth_axis = {
        "[Rotor]", {"CCW", "CW"},
        "rotPrefs", "calPrefs", "ctrlPrefs",
        "ROTOR", "CALIBRATION",
        rot_pins,
        LEDC_TIMER_0, {LEDC_CHANNEL_0, LEDC_CHANNEL_1},
        {LEDC_LS_SIG_OUT0_IDX, LEDC_LS_SIG_OUT1_IDX},
        &speed_pin, true, false,
        0,
        rot_min_angle, rot_min_angle_min, rot_min_angle_max,
        rot_max_angle, rot_max_angle_min, rot_max_angle_max,
        0.2113f, 2.73f, 30.0f, 445.0f,
        2
    };

    // Elevation: { DOWN, UP }, optional, speed via PWM or an optional DAC pin
    const AxisConfig elevation_axis = {
        "[Elevation]", {"DOWN", "UP"},
        "elRotPrefs", "elCalPrefs", "elCtrlPrefs",
        "EL_ROTOR", "EL_CALIBRATION",
        el_pins,
        LEDC_TIMER_1, {LEDC_CHANNEL_2, LEDC_CHANNEL_3},
        {LEDC_LS_SIG_OUT2_IDX, LEDC_LS_SIG_OUT3_IDX},
        &el_speed_pin, false, true,
        el_adc_channel,
        el_min_angle, el_min_angle_min, el_min_angle_max,
        el_max_angle, el_max_angle_min, el_max_angle_max,
        0.0f, 1.5f, 0.0f, 90.0f,
        1
    };

    // Shared ADS1115
    // ==============
    // Both axes read their own input of the same chip. A single-shot reading
    // (select input, wait for conversion, read result) must not be interrupted
    // by the other axis, also not from the webserver task.
    namespace {
        Adafruit_ADS1115 ads;
        std::mutex ads_mutex;
        bool ads_initialised = false;
        bool ads_ok = false;

        // => Initialise the ADS1115 once, returns wether it was found
        bool initADS() {
            std::lock_guard<std::mutex> lock(ads_mutex);
            if (!ads_initialised) {
                ads_initialised = true;
                // 16bit = 32768 values
                // GAIN_ONE: +/- 4.096V
                // -> 0.125 mV per ADC value
                ads.setGain(GAIN_ONE);
                ads_ok = ads.begin(ADC_ADDRESS);
                if (!ads_ok) {
                    Serial.println("[ADC] Failed to initialise ADS1115!");
                }
            }
            return ads_ok;
        }

        // => Read an input, ads_mutex must be locked. The library's readADC_SingleEnded()
        // waits forever if the ADC stops answering on the I2C bus, which blocks the main loop.
        // @return false if there was no result in time
        bool readADS(const uint8_t channel, int16_t &value) {
            ads.startADCReading(MUX_BY_CHANNEL[channel], false);
            // A conversion takes 8 ms at the default rate of 128 SPS
            const unsigned long start_ms = millis();
            while (!ads.conversionComplete()) {
                if (millis() - start_ms > 30) {
                    return false;
                }
            }
            value = ads.getLastConversionResults();
            return true;
        }
    }

    // *****************************
    // Define Rotation class members
    // *****************************

    // => Initialisation
    bool Rotation::init() {
        // Load settings from PREFS
        rot_prefs.begin(cfg.rot_prefs, true);
        enabled = !cfg.optional || rot_prefs.getBool("enabled", false);
        adc_channel = rot_prefs.getUChar("adcCh", cfg.adc_channel);
        use_pwm = rot_prefs.getBool("usePWM", false);
        pwm_freq = rot_prefs.getUInt("pwmFreq", rot_pwm_freq);
        reverse_delay = rot_prefs.getUInt("revDelay", rot_reverse_delay);
        min_angle = rot_prefs.getShort("minAngle", cfg.min_angle);
        max_angle = rot_prefs.getShort("maxAngle", cfg.max_angle);
        rot_prefs.end();
        if (!cfg.optional || adc_channel < el_adc_channel_min || adc_channel > el_adc_channel_max) {
            adc_channel = cfg.adc_channel;
        }
        if (min_angle < cfg.min_angle_min || min_angle > cfg.min_angle_max) {
            min_angle = cfg.min_angle;
        }
        if (max_angle < cfg.max_angle_min || max_angle > cfg.max_angle_max) {
            max_angle = cfg.max_angle;
        }
        if (reverse_delay > rot_reverse_delay_max) {
            reverse_delay = rot_reverse_delay;
        }
        if (pwm_freq < rot_pwm_freq_min || pwm_freq > rot_pwm_freq_max) {
            pwm_freq = rot_pwm_freq;
        }

        // Load calibration factors
        loadCalibration();

        // A disabled axis leaves its pins and ADC input alone
        if (!enabled) {
            Serial.print(cfg.tag);
            Serial.println(" Disabled.");
            return true;
        }

        // Init rotation pins
        bool pins_ok = initPins();
        if (!pins_ok) {
            Serial.print(cfg.tag);
            Serial.println(" Failed to initialise rotation pins!");
        }

        // Init speed pin
        if (hasDAC()) {
            dacWrite(*cfg.speed_pin, 0);
        }

        // Init ADS1115
        ads_failed = !initADS();

        return !ads_failed && pins_ok;
    }

    // => Enable / disable an optional axis and save setting
    bool Rotation::setEnabled(const bool enable) {
        if (!cfg.optional) { return enable; }
        if (enable == enabled) { return true; }
        if (enable) {
            if (!pins_initialised && !initPins()) {
                Serial.print(cfg.tag);
                Serial.println(" Failed to initialise rotation pins!");
                return false;
            }
            if (hasDAC()) {
                dacWrite(*cfg.speed_pin, 0);
            }
            ads_failed = !initADS();
            enabled = true;
        } else {
            // Pins stay outputs at HIGH level (stopped)
            stopRotor();
            enabled = false;
        }
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putBool("enabled", enabled);
        rot_prefs.end();
        return true;
    }

    // => Set ADS1115 input (optional axes only) and save setting
    bool Rotation::setADCChannel(const uint8_t channel) {
        if (!cfg.optional || channel < el_adc_channel_min || channel > el_adc_channel_max) {
            return false;
        }
        if (channel == adc_channel) { return true; }
        adc_channel = channel;
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putUChar("adcCh", channel);
        rot_prefs.end();
        return true;
    }

    // => Configure PWM timer with given frequency
    bool Rotation::configPWMTimer(const uint32_t freq) {
        ledc_timer_config_t timer = {};
        timer.speed_mode = PWM_MODE;
        timer.duty_resolution = PWM_RESOLUTION;
        timer.timer_num = cfg.pwm_timer;
        timer.freq_hz = freq;
        // With 10 bits, the APB clock (80 MHz) can't go below 77 Hz
        // and REF_TICK (1 MHz) can't go above 976 Hz.
        timer.clk_cfg = freq < 100 ? LEDC_USE_REF_TICK : LEDC_USE_APB_CLK;
        return ledc_timer_config(&timer) == ESP_OK;
    }

    // => Attach rotation pins to PWM peripheral, rotor is stopped afterwards
    // The pins are active-low. The PWM output is inverted, so that a duty of 0
    // always results in a constant HIGH level (stopped).
    bool Rotation::initPins() {
        // Make sure pins are HIGH (stopped) until PWM takes over
        for (uint8_t dir = 0; dir < 2; ++dir) {
            pinMode(cfg.pins[dir], OUTPUT);
            digitalWrite(cfg.pins[dir], HIGH);
        }

        if (!configPWMTimer(pwm_freq)) { return false; }

        for (uint8_t dir = 0; dir < 2; ++dir) {
            ledc_channel_config_t channel = {};
            channel.gpio_num = cfg.pins[dir];
            channel.speed_mode = PWM_MODE;
            channel.channel = cfg.pwm_channels[dir];
            channel.intr_type = LEDC_INTR_DISABLE;
            channel.timer_sel = cfg.pwm_timer;
            channel.duty = 0;
            channel.hpoint = 0;
            channel.flags.output_invert = 1;
            if (ledc_channel_config(&channel) != ESP_OK) { return false; }
        }
        pins_initialised = true;
        stopRotor();
        return true;
    }

    // => Write current state to rotation pins, pins_mutex must be locked
    void Rotation::applyPins() {
        // Pins of a disabled axis are never touched
        if (!pins_initialised) { return; }

        // Map 0% - 100% speed to min. duty - 100% duty
        uint32_t percent = rot_pwm_min_duty + (100 - rot_pwm_min_duty) * pwm_speed / 100;
        uint32_t active_duty = PWM_MAX_DUTY * percent / 100;

        for (int8_t dir = 0; dir < 2; ++dir) {
            bool is_active = dir == active_dir;
            bool is_pwm = is_active && use_pwm;

            ledc_set_duty(PWM_MODE, cfg.pwm_channels[dir], is_pwm ? active_duty : 0);
            ledc_update_duty(PWM_MODE, cfg.pwm_channels[dir]);

            // A new duty is only applied at the end of a PWM period, which is too slow for
            // stopping at low frequencies. So only connect the PWM signal to a pin while it's
            // needed. Otherwise the pin is a regular output and reacts immediately.
            if (is_pwm) {
                pinMatrixOutAttach(cfg.pins[dir], cfg.pwm_signals[dir], true, false);
            } else {
                digitalWrite(cfg.pins[dir], is_active ? LOW : HIGH);
                pinMatrixOutDetach(cfg.pins[dir], false, false);
            }
        }
    }

    // Calibration
    // ===========

    // => Save calibration factors to PREFS
    void Rotation::saveCalibration() {
        cal_prefs.begin(cfg.cal_prefs, false);
        cal_prefs.clear();
        cal_prefs.putFloat("u1", calibration.u1);
        cal_prefs.putFloat("u2", calibration.u2);
        cal_prefs.putFloat("a1", calibration.a1);
        cal_prefs.putFloat("a2", calibration.a2);
        cal_prefs.putFloat("offset", calibration.offset);
        cal_prefs.putFloat("r1", divider.r1);
        cal_prefs.putFloat("r2", divider.r2);
        cal_prefs.putUChar("calVer", CAL_PREFS_VERSION);
        cal_prefs.end();
    }

    // => Load calibration factors from PREFS and apply, create storage if it doesn't already exist.
    void Rotation::loadCalibration() {
        bool prefs_exists = cal_prefs.begin(cfg.cal_prefs, true);
        // Calibration voltages are ADC input voltages
        calibration.u1 = cal_prefs.getFloat("u1", cfg.cal_u1);
        calibration.u2 = cal_prefs.getFloat("u2", cfg.cal_u2);
        calibration.a1 = cal_prefs.getFloat("a1", cfg.cal_a1);
        calibration.a2 = cal_prefs.getFloat("a2", cfg.cal_a2);
        calibration.offset = cal_prefs.getFloat("offset", 0.0f);
        divider.r1 = cal_prefs.getFloat("r1", DEFAULT_DIVIDER_R1);
        divider.r2 = cal_prefs.getFloat("r2", DEFAULT_DIVIDER_R2);
        uint8_t cal_version = cal_prefs.getUChar("calVer", 1);
        cal_prefs.end();

        // Version 1 stored calibration voltages multiplied by a fixed
        // factor of 1.5. Convert them once to ADC input voltages.
        bool migrated = false;
        if (prefs_exists && cal_version < 2 && !cfg.optional) {
            calibration.u1 /= LEGACY_VOLT_FACTOR;
            calibration.u2 /= LEGACY_VOLT_FACTOR;
            migrated = true;
            Serial.print(cfg.tag);
            Serial.println(" Migrated calibration to ADC input voltages.");
        }

        // A stored calibration with identical points would divide by zero
        bool repaired = false;
        if (!isValidCalibration(calibration.u1, calibration.u2, calibration.a1, calibration.a2)) {
            calibration.u1 = cfg.cal_u1;
            calibration.u2 = cfg.cal_u2;
            calibration.a1 = cfg.cal_a1;
            calibration.a2 = cfg.cal_a2;
            repaired = true;
            Serial.print(cfg.tag);
            Serial.println(" Error: Stored calibration invalid, using default calibration.");
        }

        applyCalibration();
        if (!prefs_exists || migrated || repaired) {
            saveCalibration();
        }
    }

    // => Calculate gradient and offset from calibration factors.
    // Linear through both points, so the gradient is negative if the
    // potentiometer is wired inversely (voltage falls as the angle rises).
    void Rotation::applyCalibration() {
        calibration.d_grad = (calibration.a2 - calibration.a1) / (calibration.u2 - calibration.u1);
        calibration.u_0 = calibration.a1 - calibration.d_grad * calibration.u1;
    }

    // => Return wether two calibration points define a usable calibration
    bool Rotation::isValidCalibration(const float u1, const float u2,
                                      const float a1, const float a2) {
        if (!isfinite(u1) || !isfinite(u2) || !isfinite(a1) || !isfinite(a2)) {
            return false;
        }
        return fabsf(u2 - u1) >= CAL_MIN_VOLT_DIFF
            && fabsf(a2 - a1) >= CAL_MIN_ANGLE_DIFF;
    }

    // => Return wether the position voltage falls with increasing angle
    bool Rotation::isCalibrationInverted() const {
        return calibration.d_grad < 0.0f;
    }

    // => Set calibration factors and apply and save, false if invalid
    bool Rotation::calibrate(const float u1, const float u2,
                             const float a1, const float a2) {
        if (!isValidCalibration(u1, u2, a1, a2)) {
            return false;
        }
        calibration.u1 = u1;
        calibration.u2 = u2;
        calibration.a1 = a1;
        calibration.a2 = a2;
        applyCalibration();
        saveCalibration();
        return true;
    }


    // => Factor from ADC input voltage to rotor voltage
    float Rotation::getDividerFactor() const {
        if (divider.r2 <= 0.0f) {
            return 1.0f;
        }
        return (divider.r1 + divider.r2) / divider.r2;
    }

    // => Set voltage divider resistor values and save
    bool Rotation::setDivider(const float r1, const float r2) {
        if (r1 < 0.0f || r2 <= 0.0f) {
            return false;
        }
        divider.r1 = r1;
        divider.r2 = r2;
        saveCalibration();
        return true;
    }


    // Values
    // ======

    // => Set constant angle-offset and save calibration
    void Rotation::setAngleOffset(const float offset) {
        calibration.offset = offset;
        saveCalibration();
    }

    // => Return wether starting in given direction must wait for the reverse delay, pins_mutex must be locked
    bool Rotation::mustWaitForReverse(const int8_t dir) const {
        return last_dir >= 0 && last_dir != dir && (millis() - stop_ms) < reverse_delay;
    }

    // => Start rotation in given direction.
    // If the rotor turned the other way just before, the pins stay off until
    // the reverse delay has passed. The rotation is then started from loop().
    // Returns false if the position lock is active. It's checked with pins_mutex held:
    // locking sets the lock first and then stops the rotor, so no start can slip through.
    bool Rotation::startRotation(const uint8_t dir) {
        std::lock_guard<std::mutex> lock(pins_mutex);
        if (PositionLock::isLocked()) { return false; }
        if (active_dir == (int8_t) dir) {
            pending_dir = -1;
            return true;
        }

        // Switching directly from one direction to the other: stop first
        if (active_dir >= 0) {
            last_dir = active_dir;
            stop_ms = millis();
            active_dir = -1;
            applyPins();
        }

        if (mustWaitForReverse(dir)) {
            pending_dir = dir;
            if (verbose) {
                Serial.print(cfg.tag);
                Serial.print(" Reverse delay, waiting ");
                Serial.print(reverse_delay - (millis() - stop_ms));
                Serial.println(" ms before changing direction.");
            }
            return true;
        }
        pending_dir = -1;
        active_dir = dir;
        applyPins();
        return true;
    }

    // => Stop rotor
    void Rotation::stopRotor() {
        std::lock_guard<std::mutex> lock(pins_mutex);
        pending_dir = -1;
        if (active_dir >= 0) {
            last_dir = active_dir;
            stop_ms = millis();
        }
        active_dir = -1;
        applyPins();
    }

    // => Energize a pending rotation once the reverse delay has passed
    void Rotation::loop() {
        if (pending_dir < 0) { return; }
        std::lock_guard<std::mutex> lock(pins_mutex);
        if (PositionLock::isLocked()) {
            pending_dir = -1;
        } else if (pending_dir >= 0 && !mustWaitForReverse(pending_dir)) {
            active_dir = pending_dir;
            pending_dir = -1;
            applyPins();
        }
    }

    // => Set reverse delay in ms and save setting
    bool Rotation::setReverseDelay(const uint32_t delay_ms) {
        if (delay_ms > rot_reverse_delay_max) { return false; }
        if (delay_ms == reverse_delay) { return true; }
        reverse_delay = delay_ms;
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putUInt("revDelay", delay_ms);
        rot_prefs.end();
        return true;
    }

    // => Set rotation range in degrees and save setting
    bool Rotation::setRotationRange(const int16_t min, const int16_t max) {
        if (min < cfg.min_angle_min || min > cfg.min_angle_max) { return false; }
        if (max < cfg.max_angle_min || max > cfg.max_angle_max) { return false; }
        if (min >= max) { return false; }
        if (min == min_angle && max == max_angle) { return true; }
        min_angle = min;
        max_angle = max;
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putShort("minAngle", min);
        rot_prefs.putShort("maxAngle", max);
        rot_prefs.end();
        return true;
    }

    // => Enable / disable speed control via PWM on rotation pins and save setting
    void Rotation::setUsePWM(const bool enable) {
        {
            std::lock_guard<std::mutex> lock(pins_mutex);
            if (enable == use_pwm) { return; }
            use_pwm = enable;
            applyPins();
        }
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putBool("usePWM", enable);
        rot_prefs.end();
    }

    // => Set PWM frequency in Hz and save setting
    bool Rotation::setPWMFreq(const uint32_t freq) {
        if (freq < rot_pwm_freq_min || freq > rot_pwm_freq_max) { return false; }
        {
            std::lock_guard<std::mutex> lock(pins_mutex);
            if (freq == pwm_freq) { return true; }
            if (!configPWMTimer(freq)) {
                // Go back to previous frequency
                configPWMTimer(pwm_freq);
                return false;
            }
            pwm_freq = freq;
        }
        rot_prefs.begin(cfg.rot_prefs, false);
        rot_prefs.putUInt("pwmFreq", freq);
        rot_prefs.end();
        return true;
    }

    // => Set speed (0% to 100%) via PWM on rotation pins
    void Rotation::setSpeedPWM(const uint8_t speed) {
        std::lock_guard<std::mutex> lock(pins_mutex);
        pwm_speed = speed > 100 ? 100 : speed;
        applyPins();
    }

    // => Set DAC voltage on speed pin
    void Rotation::setSpeedDAC(const uint8_t speed) const {
        if (!enabled || !hasDAC()) { return; }
        if (speed == 0) {
            dacDisable(*cfg.speed_pin);
        } else {
            dacWrite(*cfg.speed_pin, (uint8_t) std::round(speed * 2.55f));
        }
    }

    // => Get current raw ADC value
    uint16_t Rotation::getADCValue() {
        update();
        return last_adc_value;
    }

    // => Get current ADC voltage
    float Rotation::getADCVolts() {
        update();
        return last_adc_volts;
    }

    // => Get rotor's current azimuth angle, a new value is pulled from ADC
    float Rotation::getAngle() {
        update();
        return last_angle;
    }

    // => Read ADC and update last rotor position values
    void Rotation::update() {
        if (enabled && !ads_failed) {
            // Don't waste time on an ADC that stopped answering, retry once per second
            if (isReadFailing() && millis() - failed_read_ms < 1000) {
                return;
            }

            // Read ADC and compute volts
            {
                std::lock_guard<std::mutex> lock(ads_mutex);
                int16_t value;
                if (!readADS(adc_channel, value)) {
                    failed_read_ms = millis();
                    if (failed_reads < 3 && ++failed_reads == 3) {
                        Serial.println("[ADC] ADS1115 stopped answering!");
                    }
                    return;
                }
                failed_reads = 0;
                last_adc_value = value;
                last_adc_volts = ads.computeVolts(last_adc_value);
            }
            last_ms = millis();

            // Calculate angle using calibration
            last_angle = calibration.d_grad * last_adc_volts
                       + calibration.u_0 + calibration.offset;
        }
    }
}
