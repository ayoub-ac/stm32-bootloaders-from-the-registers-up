# STM32 Bootloaders from the Registers Up — example code

Companion code for the book **STM32 Bootloaders from the Registers Up** by Marcus Kellner: a complete bootloader for ST's NUCLEO-G431RB board (STM32G4, Arm Cortex-M4F), written in plain register-level C with no HAL and no bootloader library. It covers firmware updates over the ST-LINK's virtual COM port, A/B slots, a power-safe boot log, watchdog trials and automatic rollback.

Every program in the book is here: the bootloader in `boot/code/boot/` and one folder per chapter program under `boot/code/chNN/`. Every lab has a script that programs the board, records its console and checks the output. The labs use only the board itself, with nothing attached.

## What you need

- A NUCLEO-G431RB board and a USB cable with a Micro-B plug for its ST-LINK connector.
- Arm GNU Toolchain (`arm-none-eabi-gcc`, 14.2.Rel1 or later), GNU Make, OpenOCD 0.12 or later, Python 3 with `pyserial`, and Git.

On Windows, MSYS2 provides Make, OpenOCD and Python in one place.

## Quick start

```sh
git clone https://github.com/ayoub-ac/stm32-bootloaders-from-the-registers-up.git
cd stm32-bootloaders-from-the-registers-up/boot
sh tools/fetch-sources.sh          # once: ST device header and Arm CMSIS core (pinned)
cd code/ch01/info
make                               # build
make flash                         # program the board through OpenOCD
```

The console is USART2 on PA2 and PA3, which reach the ST-LINK's virtual COM port, at 115200 baud, 8N1.

Every check from one command, with the board connected:

```sh
cd boot
sh tools/check-all.sh
```

It fetches the pinned sources, checks that every source line fits a printed listing, builds the bootloader and every example with `-Werror`, runs the labs on the board and ends with `check-all: ok`. The labs of Chapters 6 to 9 share the board's state (the bootloader, its log and both slots) and run in order. To run one lab: `python3 tools/labs.py <name>`.

**Chapter 9 cuts updates on purpose.** Its labs reset the board in the middle of erasing and writing flash to show that it always comes back with a working version. They only touch the board's own flash.

## Layout

| Folder | What |
|---|---|
| `boot/code/boot/` | The bootloader |
| `boot/code/common/` | Startup code, vector table, linker scripts and the shared `common.mk` rules |
| `boot/code/lib/` | Clock, console, flash, CRC, image format, boot log and application helpers |
| `boot/code/chNN/` | The programs of chapter NN |
| `boot/tools/` | `fetch-sources.sh`, `check-all.sh`, `board.py` (program, record, type), `labs.py` (one check per lab), `mkimage.py` (image format), `blflash.py` and `rombl.py` (update and ROM bootloader clients), `cut.py` (Chapter 9's interrupted updates) and the listing-width check |

`fetch-sources.sh` puts the outside sources in `boot/third_party/`, and `labs.py` writes its results to `boot/research/`; neither folder is part of the repository.

## Errata and questions

Corrections to the book are listed in this repository's [issues](https://github.com/ayoub-ac/stm32-bootloaders-from-the-registers-up/issues). If you find an error in the book or the code, please open an issue with the page or listing number.

## License

The example code is released under the [MIT license](LICENSE). The files fetched by `fetch-sources.sh` keep their own licenses (ST's cmsis-device-g4 and Arm's CMSIS: Apache-2.0).

STM32 is a trademark of STMicroelectronics. Arm and Cortex are trademarks of Arm Limited (or its subsidiaries). This project is independent and is not affiliated with, endorsed by, or sponsored by STMicroelectronics or Arm.
