/*
 * Linker script for the Neo-81 main board bring-up firmware (STM32H743VGT6).
 *
 * Bank 1 only: 512 KB at 0x08000000. The VG's bank 2 sits at 0x08100000 after
 * a 512 KB hole, and ROM DFU V9.1 has a bank 2 erase bug, so a bring-up image
 * stays out of it and flashes as one .bin [IC_GUIDE §1 Gotchas, "The VG's 1 MB
 * isn't contiguous" and "V9.1 (0x91)"; FIRST_FLASH step 10].
 *
 * RAM: everything (data, bss, stack) lives in the 128 KB DTCM. No DMA is used,
 * so nothing needs AXI SRAM.
 */

ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
  DTCM  (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

/* Initial stack pointer 16 bytes below the end of RAM: the ROM bootloader's
 * jump (dfu-util ":leave", and the "dfu" command) fails if the application's
 * stack pointer is at RAM end [IC_GUIDE §1 Gotchas "USB DFU", AN2606 Table 146
 * "Application stack pointer must be lower than (RAM end address - 16 bytes)"]. */
_estack = ORIGIN(DTCM) + LENGTH(DTCM) - 16;
_Min_Stack_Size = 0x2000;  /* 8 KB reserved for the stack (checked below) */

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    KEEP(*(.init))
    KEEP(*(.fini))
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } >FLASH

  .preinit_array :
  {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array*))
    PROVIDE_HIDDEN(__preinit_array_end = .);
  } >FLASH
  .init_array :
  {
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
    PROVIDE_HIDDEN(__init_array_end = .);
  } >FLASH
  .fini_array :
  {
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT(.fini_array.*)))
    KEEP(*(.fini_array*))
    PROVIDE_HIDDEN(__fini_array_end = .);
  } >FLASH

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >DTCM AT> FLASH

  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >DTCM

  /* Survives a software reset (not zeroed by the startup code): holds the
   * "enter DFU" request across the reset in the "dfu" command. */
  .noinit (NOLOAD) :
  {
    . = ALIGN(4);
    *(.noinit)
    *(.noinit*)
    . = ALIGN(4);
    PROVIDE(end = .);
    PROVIDE(_end = .);
  } >DTCM

  .ARM.attributes 0 : { *(.ARM.attributes) }
}

ASSERT(_end + _Min_Stack_Size <= _estack, "DTCM overflow: data + bss + stack do not fit")
ASSERT(_estack <= ORIGIN(DTCM) + LENGTH(DTCM) - 16, "_estack must be >= 16 bytes below RAM end")
