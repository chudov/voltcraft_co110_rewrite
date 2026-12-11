/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * LED driver with software PWM, implements the Zephyr LED API (led_on, led_off,
 * led_set_brightness 0..100) for GPIO LEDs described by "voltcraft,swpwm-leds".
 * A 100 us timer steps through 32 phases (about 310 Hz). The timer only runs while at least
 * one LED has an intermediate brightness (dark mode); LEDs that are fully on or off are
 * driven statically. Temporary solution, it can be replaced by a hardware PWM driver without
 * changes in the application.
 */
#define DT_DRV_COMPAT voltcraft_swpwm_leds

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/led.h>

#define PWM_STEPS 32
#define PWM_STEP_US 100

#define LED_SPEC(node_id) GPIO_DT_SPEC_GET(node_id, gpios),

static const struct gpio_dt_spec specs[] = {
	DT_INST_FOREACH_CHILD_STATUS_OKAY(0, LED_SPEC)
};
#define NUM_LEDS ARRAY_SIZE(specs)

static volatile uint8_t duty[NUM_LEDS]; /* on-time in steps, 0..PWM_STEPS */
static int8_t last[NUM_LEDS];
static uint8_t step;
static bool timer_on;
static struct k_spinlock lock;

static void pwm_tick(struct k_timer *t)
{
	ARG_UNUSED(t);

	for (size_t i = 0; i < NUM_LEDS; i++) {
		uint8_t d = duty[i];
		int8_t on = (d >= PWM_STEPS) ? 1 : (step < d ? 1 : 0);

		if (last[i] != on) {
			gpio_pin_set_dt(&specs[i], on);
			last[i] = on;
		}
	}
	step = (step + 1) % PWM_STEPS;
}

K_TIMER_DEFINE(pwm_timer, pwm_tick, NULL);

/* start or stop the timer as needed; the caller holds the lock */
static void update_timer(void)
{
	bool need = false;

	for (size_t i = 0; i < NUM_LEDS; i++) {
		if (duty[i] > 0 && duty[i] < PWM_STEPS) {
			need = true;
		}
	}
	if (need && !timer_on) {
		step = 0;
		k_timer_start(&pwm_timer, K_USEC(PWM_STEP_US), K_USEC(PWM_STEP_US));
		timer_on = true;
		return;
	}
	if (!need) {
		if (timer_on) {
			k_timer_stop(&pwm_timer);
			timer_on = false;
		}
		for (size_t i = 0; i < NUM_LEDS; i++) { /* every LED is fully on or off */
			int8_t on = duty[i] >= PWM_STEPS ? 1 : 0;

			if (last[i] != on) {
				gpio_pin_set_dt(&specs[i], on);
				last[i] = on;
			}
		}
	}
}

static int swpwm_set_brightness(const struct device *dev, uint32_t led, uint8_t value)
{
	ARG_UNUSED(dev);

	if (led >= NUM_LEDS || value > LED_BRIGHTNESS_MAX) {
		return -EINVAL;
	}
	uint32_t d = ((uint32_t)value * PWM_STEPS + 50) / 100;

	if (value != 0 && d == 0) {
		d = 1; /* any non-zero brightness stays visible */
	}
	k_spinlock_key_t key = k_spin_lock(&lock);

	duty[led] = (uint8_t)d;
	update_timer();
	k_spin_unlock(&lock, key);
	return 0;
}

static int swpwm_on(const struct device *dev, uint32_t led)
{
	return swpwm_set_brightness(dev, led, LED_BRIGHTNESS_MAX);
}

static int swpwm_off(const struct device *dev, uint32_t led)
{
	return swpwm_set_brightness(dev, led, 0);
}

static int swpwm_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	for (size_t i = 0; i < NUM_LEDS; i++) {
		if (!gpio_is_ready_dt(&specs[i])) {
			return -ENODEV;
		}
		gpio_pin_configure_dt(&specs[i], GPIO_OUTPUT_INACTIVE);
		last[i] = 0;
		duty[i] = 0;
	}
	return 0; /* the timer starts when an LED gets an intermediate brightness */
}

static DEVICE_API(led, swpwm_api) = {
	.on = swpwm_on,
	.off = swpwm_off,
	.set_brightness = swpwm_set_brightness,
};

DEVICE_DT_INST_DEFINE(0, swpwm_init, NULL, NULL, NULL, POST_KERNEL,
		      CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &swpwm_api);
