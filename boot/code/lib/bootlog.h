#ifndef BOOTLOG_H
#define BOOTLOG_H
#include <stdint.h>

/* The boot log: what happened to the slots, as 8-byte records
 * appended to one of two flash pages (Chapter 7). */
enum log_type {
    LOG_PAGE = 1,       /* value: the page's sequence number */
    LOG_INSTALL,        /* slot holds a new, checked image: version */
    LOG_ATTEMPT,        /* trial boot number value of that image */
    LOG_CONFIRM,        /* the image ran and confirmed: version */
    LOG_REJECT,         /* trials used up, image given up: version */
};

#define LOG_NONE (-1)
#define LOG_MAX_ATTEMPTS 3u

struct boot_state {
    int active;                 /* confirmed slot (0 = A, 1 = B) */
    uint32_t active_version;
    int pending;                /* installed, not yet confirmed */
    uint32_t pending_version;
    uint32_t attempts;          /* trial boots of the pending image */
    /* Where the log is: */
    int page;                   /* 0 or 1; LOG_NONE: no log yet */
    uint32_t seq;               /* that page's sequence number */
    uint32_t next;              /* offset of the first free record */
    uint32_t records, bad;      /* valid and unreadable records */
};

void log_read(struct boot_state *s);
/* Append a record and apply it to s; 0 or FLASH_SR error bits. */
uint32_t log_append(struct boot_state *s, enum log_type type,
                    int slot, uint32_t value);
uint32_t slot_addr(int slot);
#endif
