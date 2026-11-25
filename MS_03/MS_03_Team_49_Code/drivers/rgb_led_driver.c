#include "rgb_led_driver.h"

static rgb_color_t current_color = RGB_COLOR_OFF;

static inline bool level_for(bool on)
{
    return RGB_ACTIVE_HIGH ? on : !on;
}

void rgb_led_init(void)
{
    gpio_init(RGB_RED_PIN);
    gpio_put(RGB_RED_PIN, level_for(false));
    gpio_set_dir(RGB_RED_PIN, GPIO_OUT);

    gpio_init(RGB_GREEN_PIN);
    gpio_put(RGB_GREEN_PIN, level_for(false));
    gpio_set_dir(RGB_GREEN_PIN, GPIO_OUT);

    gpio_init(RGB_BLUE_PIN);
    gpio_put(RGB_BLUE_PIN, level_for(false));
    gpio_set_dir(RGB_BLUE_PIN, GPIO_OUT);

    current_color = RGB_COLOR_OFF;
}

void rgb_led_set_raw(bool red_on, bool green_on, bool blue_on)
{
    gpio_put(RGB_RED_PIN,   level_for(red_on));
    gpio_put(RGB_GREEN_PIN, level_for(green_on));
    gpio_put(RGB_BLUE_PIN,  level_for(blue_on));
}

void rgb_led_set_color(rgb_color_t color)
{
    current_color = color;
    switch (color) {
        case RGB_COLOR_RED:     rgb_led_set_raw(true,  false, false); break;
        case RGB_COLOR_GREEN:   rgb_led_set_raw(false, true,  false); break;
        case RGB_COLOR_BLUE:    rgb_led_set_raw(false, false, true);  break;
        case RGB_COLOR_YELLOW:  rgb_led_set_raw(true,  true,  false); break;
        case RGB_COLOR_CYAN:    rgb_led_set_raw(false, true,  true);  break;
        case RGB_COLOR_MAGENTA: rgb_led_set_raw(true,  false, true);  break;
        case RGB_COLOR_WHITE:   rgb_led_set_raw(true,  true,  true);  break;
        case RGB_COLOR_OFF:
        default:                rgb_led_set_raw(false, false, false); break;
    }
}

rgb_color_t rgb_led_get_color(void)
{
    return current_color;
}
