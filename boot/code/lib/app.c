/*
 * app.c - what every application in a slot does (Chapter 8): find
 * out which slot it runs from, read its version from its own image
 * header, and confirm itself in the boot log once it works.
 */
#include "stm32g4xx.h"
#include "app.h"
#include "bootlog.h"
#include "clock.h"
#include "image.h"
#include "iwdg.h"
#include "layout.h"
#include "uart.h"

void app_init(void)
{
    iwdg_kick();            /* the bootloader started the watchdog */
    clock_init();
    uart_init(APB1_HZ);
}

int app_slot(void)
{
    return SCB->VTOR == MAP_SLOT_A + MAP_HEADER_SIZE ? 0 : 1;
}

uint32_t app_version(void)
{
    return image_header_at(slot_addr(app_slot()))->version;
}

int app_confirm(void)
{
    struct boot_state s;
    log_read(&s);
    if (s.pending != app_slot())
        return 0;                       /* nothing to confirm */
    return log_append(&s, LOG_CONFIRM, app_slot(), app_version())
           ? -1 : 1;
}
