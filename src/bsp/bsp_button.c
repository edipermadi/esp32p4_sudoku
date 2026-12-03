/**
 * @file bsp_button.c
 * @ingroup bsp
 * @brief The BOOT button, read as an ordinary input once the board has started.
 *
 * BOOT pulls GPIO35 low. The ROM only looks at it at reset (held: download mode); after that the pin is
 * free, so with its pull-up it reads 1, and 0 while the button is held.
 */
#include "bsp_board.h"
#include "driver/gpio.h"

/* (documented in bsp_board.h) */
void bsp_boot_button_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BSP_BOOT_BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
}

/* (documented in bsp_board.h) */
bool is_bsp_boot_button_down(void)
{
    return gpio_get_level((gpio_num_t)BSP_BOOT_BUTTON_GPIO) == 0;
}
