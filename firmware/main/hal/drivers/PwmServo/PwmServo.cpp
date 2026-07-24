/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "PwmServo.h"

#include <mooncake_log.h>
#include <settings.h>
#include <esp_err.h>
#include <cstring>

static const std::string_view _tag = "PwmServo";

int PwmServo::ledc_timer_counter   = 0;
bool PwmServo::ledc_timer_init_done = false;

PwmServo::PwmServo(gpio_num_t gpio_num,
                   ledc_channel_t channel,
                   int freq_hz,
                   int pulse_min_us,
                   int pulse_max_us,
                   int angle_min,
                   int angle_max)
    : _gpio_num(gpio_num),
      _ledc_channel(channel),
      _pulse_min_us(pulse_min_us),
      _pulse_max_us(pulse_max_us),
      _angle_min(angle_min),
      _angle_max(angle_max)
{
    _angle_range = _angle_max - _angle_min;

    // Determine LEDC timer index based on channel grouping
    // LEDC timers are shared: channels 0-3 use timer 0, channels 4-7 use timer 1
    if (channel < 4) {
        _ledc_timer = LEDC_TIMER_0;
    } else {
        _ledc_timer = LEDC_TIMER_1;
    }

    mclog::tagInfo(_tag,
                   "PwmServo configured: gpio={}, channel={}, timer={}, freq={}Hz, "
                   "pulse=[{}-{}]us, angle=[{}-{}]",
                   static_cast<int>(gpio_num), static_cast<int>(channel),
                   static_cast<int>(_ledc_timer), freq_hz,
                   pulse_min_us, pulse_max_us, angle_min, angle_max);
}

PwmServo::~PwmServo()
{
    // Stop PWM output
    ledc_stop(LEDC_LOW_SPEED_MODE, _ledc_channel, 0);

    // Release GPIO
    gpio_reset_pin(_gpio_num);

    ledc_timer_counter--;
    if (ledc_timer_counter <= 0) {
        ledc_timer_pause(LEDC_LOW_SPEED_MODE, _ledc_timer);
        ledc_timer_rst(LEDC_LOW_SPEED_MODE, _ledc_timer);
        ledc_timer_init_done = false;
        ledc_timer_counter   = 0;
    }

    mclog::tagInfo(_tag, "PwmServo destroyed: gpio={}", static_cast<int>(_gpio_num));
}

void PwmServo::init()
{
    // --- 1. Initialize LEDC timer (shared across channels) ---
    if (!ledc_timer_init_done) {
        ledc_timer_config_t timer_cfg = {};
        timer_cfg.speed_mode         = LEDC_LOW_SPEED_MODE;
        timer_cfg.duty_resolution    = static_cast<ledc_timer_bit_t>(LEDC_RESOLUTION);
        timer_cfg.timer_num          = _ledc_timer;
        timer_cfg.freq_hz            = 50;  // Standard servo frequency
        timer_cfg.clk_cfg            = LEDC_AUTO_CLK;

        esp_err_t err = ledc_timer_config(&timer_cfg);
        if (err != ESP_OK) {
            mclog::tagError(_tag, "ledc_timer_config failed: {}", esp_err_to_name(err));
            return;
        }

        // Install fade service (required by ledc_set_duty_and_update)
        err = ledc_fade_func_install(0);
        if (err != ESP_OK) {
            mclog::tagError(_tag, "ledc_fade_func_install failed: {}", esp_err_to_name(err));
            return;
        }

        ledc_timer_init_done = true;
    }

    ledc_timer_counter++;

    // --- 2. Configure LEDC channel ---
    // Map initial 0° angle to pulse width, then to LEDC duty
    int initial_pulse_us = angle_to_pulse_us(0);
    uint32_t initial_duty = (static_cast<uint64_t>(initial_pulse_us) * LEDC_MAX_DUTY) / 20000;

    ledc_channel_config_t ch_cfg = {};
    ch_cfg.gpio_num       = _gpio_num;
    ch_cfg.speed_mode     = LEDC_LOW_SPEED_MODE;
    ch_cfg.channel        = _ledc_channel;
    ch_cfg.intr_type      = LEDC_INTR_DISABLE;
    ch_cfg.timer_sel      = _ledc_timer;
    ch_cfg.duty           = initial_duty;
    ch_cfg.hpoint         = 0;

    esp_err_t err = ledc_channel_config(&ch_cfg);
    if (err != ESP_OK) {
        mclog::tagError(_tag, "ledc_channel_config for gpio {} failed: {}", static_cast<int>(_gpio_num), esp_err_to_name(err));
        return;
    }
    _current_duty = static_cast<int>(initial_duty);

    // --- 3. Load zero offset from NVS ---
    const auto nvs_key = std::string(NVS_KEY_PREFIX) + std::to_string(_ledc_channel);
    {
        Settings settings(NVS_NS, false);
        _zero_offset = settings.GetInt(nvs_key.c_str(), _default_zero_offset);

        // Sanity check offset
        if (_zero_offset < -900 || _zero_offset > 900) {
            mclog::tagWarn(_tag, "invalid zero offset {} from NVS, resetting to 0", _zero_offset);
            _zero_offset = _default_zero_offset;

            Settings write_settings(NVS_NS, true);
            write_settings.SetInt(nvs_key.c_str(), _zero_offset);
        }
    }

    mclog::tagInfo(_tag, "PwmServo init ok: gpio={}, ch={}, zero_offset={}",
                   static_cast<int>(_gpio_num), static_cast<int>(_ledc_channel), _zero_offset);

    // Let the base class finish init (teleport animation and disable torque initially)
    Servo::init();
}

void PwmServo::set_angle_impl(int angle)
{
    // Apply zero offset
    int corrected_angle = angle + _zero_offset;

    int pulse_us = angle_to_pulse_us(corrected_angle);
    apply_pwm(pulse_us);
}

void PwmServo::setTorqueEnabled(bool enabled)
{
    if (enabled) {
        if (!_torque_enabled) {
            // Re-apply current duty to restore PWM signal
            ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE, _ledc_channel, _current_duty, 0);
        }
        _torque_enabled = true;
    } else {
        // Set duty to 0 to remove PWM = torque released
        ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE, _ledc_channel, 0, 0);
        _torque_enabled = false;
    }

    mclog::tagInfo(_tag, "torque {}: gpio={}", enabled ? "enabled" : "disabled",
                   static_cast<int>(_gpio_num));
}

bool PwmServo::getTorqueEnabled()
{
    return _torque_enabled;
}

void PwmServo::setCurrentAngleAsZero()
{
    // Read current animation angle as base
    int current_raw_angle = Servo::getCurrentAngle();

    // zero_offset shifts future angle: if we're at physical position X,
    // we want subsequent requests for 0 to map to X.
    // zero_offset = -current_raw_angle
    int new_offset = -current_raw_angle;

    // Clamp to sane range
    if (new_offset < -900) new_offset = -900;
    if (new_offset > 900) new_offset = 900;

    _zero_offset = new_offset;

    // Persist to NVS
    const auto nvs_key = std::string(NVS_KEY_PREFIX) + std::to_string(_ledc_channel);
    Settings settings(NVS_NS, true);
    settings.SetInt(nvs_key.c_str(), _zero_offset);

    mclog::tagInfo(_tag, "zero calibration: gpio={}, offset={}", static_cast<int>(_gpio_num), _zero_offset);
}

void PwmServo::resetZeroCalibration()
{
    _zero_offset = _default_zero_offset;

    const auto nvs_key = std::string(NVS_KEY_PREFIX) + std::to_string(_ledc_channel);
    Settings settings(NVS_NS, true);
    settings.SetInt(nvs_key.c_str(), _zero_offset);

    mclog::tagInfo(_tag, "zero calibration reset: gpio={}", static_cast<int>(_gpio_num));
}

// ---- Private helpers ----

int PwmServo::angle_to_pulse_us(int angle) const
{
    // Clamp angle to valid range
    if (angle < _angle_min) angle = _angle_min;
    if (angle > _angle_max) angle = _angle_max;

    // Map angle (0.1°) to pulse width (µs)
    float ratio = static_cast<float>(angle - _angle_min) / static_cast<float>(_angle_range);
    int pulse_us = _pulse_min_us + static_cast<int>(ratio * (_pulse_max_us - _pulse_min_us));

    return pulse_us;
}

void PwmServo::apply_pwm(int pulse_us)
{
    if (pulse_us < 0) pulse_us = 0;
    if (pulse_us > _pulse_max_us) pulse_us = _pulse_max_us;

    // Convert pulse width (µs) to LEDC duty at 14-bit resolution
    // Period at 50Hz = 20000µs
    // duty = pulse_us * LEDC_MAX_DUTY / 20000
    uint32_t duty = (static_cast<uint64_t>(pulse_us) * LEDC_MAX_DUTY) / 20000;
    if (duty > LEDC_MAX_DUTY) duty = LEDC_MAX_DUTY;

    _current_duty = static_cast<int>(duty);

    ledc_set_duty_and_update(LEDC_LOW_SPEED_MODE, _ledc_channel, duty, 0);
}
