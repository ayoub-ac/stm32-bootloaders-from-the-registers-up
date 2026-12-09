/* crash - a new version that faults at once: an undefined
 * instruction ends in the HardFault handler, a loop. */
#include "app.h"
#include "print.h"

int main(void)
{
    app_init();
    print("\ncrash: version %lu in slot %c, faulting now\n",
          (unsigned long)app_version(), 'A' + app_slot());
    __builtin_trap();               /* UDF: a HardFault */
}
