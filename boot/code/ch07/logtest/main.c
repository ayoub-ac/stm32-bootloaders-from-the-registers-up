/* logtest - drive the boot log through 1000 updates' worth of
 * records on its real pages (8 and 9), reading it back from flash
 * after every append and comparing with a copy kept in RAM. Erases
 * the board's boot log: run code/boot's labs again afterwards. */
#include "stm32g4xx.h"
#include "bootlog.h"
#include "clock.h"
#include "cycles.h"
#include "flash.h"
#include "layout.h"
#include "print.h"
#include "uart.h"

static int same(const struct boot_state *a,
                const struct boot_state *b)
{
    return a->active == b->active && a->pending == b->pending
        && (a->active < 0 || a->active_version == b->active_version)
        && (a->pending < 0
            || (a->pending_version == b->pending_version
                && a->attempts == b->attempts))
        && a->page == b->page && a->seq == b->seq
        && a->next == b->next;
}

int main(void)
{
    clock_init();
    uart_init(APB1_HZ);
    cycles_init();
    print("\nlogtest\n");
    for (unsigned p = 0; p < MAP_LOG_PAGES; p++)
        flash_erase_page(flash_page_of(MAP_LOG_ADDR) + p);

    struct boot_state s, back;
    log_read(&s);
    print("empty log: page %d, active %d, pending %d\n", s.page,
          s.active, s.pending);

    uint32_t appends = 0, mismatches = 0, errors = 0, compactions = 0;
    uint32_t worst_append = 0, worst_compact = 0;
    int last_page = s.page;
    for (uint32_t v = 1; v <= 1000; v++) {
        int slot = s.active == 0 ? 1 : 0;
        /* One update: install, one or two trials, then confirm; every
         * fifth version is rejected after three trials. */
        uint32_t trials = v % 5 == 0 ? 3 : 1 + v % 2;
        struct { enum log_type t; uint32_t value; } steps[6];
        unsigned n = 0;
        steps[n].t = LOG_INSTALL; steps[n++].value = v;
        for (uint32_t k = 1; k <= trials; k++) {
            steps[n].t = LOG_ATTEMPT; steps[n++].value = k;
        }
        if (v % 5 == 0) {
            steps[n].t = LOG_REJECT; steps[n++].value = v;
        } else {
            steps[n].t = LOG_CONFIRM; steps[n++].value = v;
        }
        for (unsigned i = 0; i < n; i++) {
            uint32_t t0 = cycles_now();
            errors += log_append(&s, steps[i].t, slot,
                                 steps[i].value) != 0;
            uint32_t dt = cycles_now() - t0;
            appends++;
            if (s.page != last_page) {
                compactions++;
                last_page = s.page;
                if (dt > worst_compact)
                    worst_compact = dt;
            } else if (dt > worst_append) {
                worst_append = dt;
            }
            log_read(&back);
            mismatches += !same(&s, &back);
        }
    }
    print("%lu appends, %lu compactions, %lu flash errors, "
          "%lu read-back mismatches\n", (unsigned long)appends,
          (unsigned long)compactions, (unsigned long)errors,
          (unsigned long)mismatches);
    print("worst append %lu us, "
          "worst append with compaction %lu us\n",
          (unsigned long)(worst_append / 170u),
          (unsigned long)(worst_compact / 170u));
    print("final: page %d, sequence %lu, active slot %c v%lu, "
          "pending %d\n",
          s.page, (unsigned long)s.seq, 'A' + s.active,
          (unsigned long)s.active_version, s.pending);
    print("done\n");
    for (;;) {
    }
}
