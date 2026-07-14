/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstdint>
#include <driver/ledc.h>
#include <driver/gpio.h>
#include <stackchan/motion/servo.h>

/**
 * @brief Standard 50Hz PWM servo driver (SG90, MG90, etc.)
 *
 * Uses ESP32-S3 LEDC hardware to generate standard servo PWM.
 * No position feedback — angle tracking relies on internal animation state.
 * Torque control is done by setting/clearing the PWM signal.
 */
class PwmServo : public stackchan::motion::Servo {
public:
    /**
     * @brief Construct a new PwmServo object
     *
     * @param gpio_num   GPIO pin for PWM output
     * @param channel    LEDC channel (0-7)
     * @param freq_hz    PWM frequency (default 50Hz for standard servos)
     * @param pulse_min  Minimum pulse width in microseconds (default 500 for SG90)
     * @param pulse_max  Maximum pulse width in microseconds (default 2500 for SG90)
     * @param angle_min  Minimum angle in tenths of a degree (default 0)
     * @param angle_max  Maximum angle in tenths of a degree (default 1800)
     */
    PwmServo(gpio_num_t gpio_num,
             ledc_channel_t channel,
             int freq_hz = 50,
             int pulse_min_us = 500,
             int pulse_max_us = 2500,
             int angle_min = 0,
             int angle_max = 1800);

    /**
     * @brief Destroy the PwmServo object
     */
    ~PwmServo() override;

    /**
     * @brief Initialize LEDC timer and channel
     */
    void init() override;

    // ---- Servo interface overrides ----

    /**
     * @brief Set target angle via PWM (called by base class animation)
     */
    void set_angle_impl(int angle) override;

    /**
     * @brief Enable/disable torque by toggling PWM signal
     */
    void setTorqueEnabled(bool enabled) override;

    /**
     * @brief Check if torque is enabled
     */
    bool getTorqueEnabled() override;

    /**
     * @brief Calibrate current position as zero (store offset in NVS)
     */
    void setCurrentAngleAsZero() override;

    /**
     * @brief Reset zero calibration to factory default
     */
    void resetZeroCalibration() override;

private:
    gpio_num_t _gpio_num;
    ledc_channel_t _ledc_channel;
    ledc_timer_t _ledc_timer;

    int _pulse_min_us;
    int _pulse_max_us;
    int _angle_min;      // in 0.1°
    int _angle_max;      // in 0.1°
    int _angle_range;    // _angle_max - _angle_min

    int _zero_offset;    // NVS-stored zero calibration offset (in 0.1°)
    int _default_zero_offset = 0;

    bool _torque_enabled = false;

    // Current LEDC duty cycle value (register value)
    int _current_duty = 0;

    static constexpr int LEDC_RESOLUTION = 14;
    static constexpr int LEDC_MAX_DUTY   = (1 << LEDC_RESOLUTION) - 1;  // 16383
    static constexpr const char* NVS_NS           = "servo";
    static constexpr const char* NVS_KEY_PREFIX   = "pwm_zero_offset_";

    /**
     * @brief Map angle (0.1° units) to pulse width (μs)
     */
    int angle_to_pulse_us(int angle) const;

    /**
     * @brief Convert pulse width (μs) to LEDC duty and apply
     */
    void apply_pwm(int pulse_us);

    static int ledc_timer_counter;
    static bool ledc_timer_init_done;
};
