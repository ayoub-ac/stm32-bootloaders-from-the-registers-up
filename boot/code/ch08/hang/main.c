/* hang - a new version that starts, then stops in a loop: it never
 * confirms and never kicks the watchdog again. */
#include "app.h"
#include "print.h"

int main(void)
{
    app_init();
    print("\nhang: version %lu in slot %c, stuck from here\n",
          (unsigned long)app_version(), 'A' + app_slot());
    for (;;) {
    }
}
