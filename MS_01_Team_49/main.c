#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"

/*
 * PIN DEFINITIONS
 * Button 1 (Positive Logic): GPIO 14 -> pull-down, connect other leg to 3.3V
 * Button 2 (Negative Logic): GPIO 13 -> pull-up, connect other leg to GND
 * LED: Onboard LED via CYW43 chip (Pico 2W)
 */
#define BUTTON_POSITIVE_PIN 14
#define BUTTON_NEGATIVE_PIN 13

int main(void) {
    /* Initialize all standard I/O */
    stdio_init_all();

    /* Initialize the CYW43 wireless chip */
    if (cyw43_arch_init()) {
        printf("Failed to initialize the Pico 2 W wireless chip.\n");
        return -1;
    }

    /* Start with LED off */
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);

    /* Configure Button 1 - Positive Logic (active HIGH) */
    gpio_init(BUTTON_POSITIVE_PIN);
    gpio_set_dir(BUTTON_POSITIVE_PIN, GPIO_IN);
    gpio_pull_down(BUTTON_POSITIVE_PIN);

    /* Configure Button 2 - Negative Logic (active LOW) */
    gpio_init(BUTTON_NEGATIVE_PIN);
    gpio_set_dir(BUTTON_NEGATIVE_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_NEGATIVE_PIN);

    bool led_state = false;
    bool positive_prev = false;
    bool negative_prev = false;

    printf("Button-controlled LED ready.\n");

    while (true) {
        /* Read both buttons */
        bool positive_pressed = gpio_get(BUTTON_POSITIVE_PIN);       /* HIGH = pressed */
        bool negative_pressed = !gpio_get(BUTTON_NEGATIVE_PIN);      /* Invert: HIGH = pressed */

        /* Rising edge on Button 1 -> turn LED ON */
        if (positive_pressed && !positive_prev) {
            sleep_ms(30);
            if (gpio_get(BUTTON_POSITIVE_PIN)) {
                led_state = true;
                cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, true);
                printf("LED ON\n");
            }
        }

        /* Rising edge on Button 2 -> turn LED OFF */
        if (negative_pressed && !negative_prev) {
            sleep_ms(30);
            if (!gpio_get(BUTTON_NEGATIVE_PIN)) {
                led_state = false;
                cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);
                printf("LED OFF\n");
            }
        }

        /* Update previous states */
        positive_prev = positive_pressed;
        negative_prev = negative_pressed;

        sleep_ms(10);
    }
}