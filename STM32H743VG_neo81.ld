/*
 * Linker script for the Neo-81 calculator on the main board (STM32H743VGT6).
 * Hand-written: h743/generate.sh never copies CubeMX's STM32H743xG_flash.ld.
 *
 * FLASH. The VG's 1 MB is two 512 KB banks with a 512 KB hole between them
 * [IC_GUIDE §1 Gotchas "The VG's 1 MB isn't contiguous"]. Bank 1 holds the
 * vectors and the application; bank 2 holds LVGL's code and constants, the
 * largest self-contained block (≈ 280 KB; CMakeLists.txt builds it with -Os
 * in every build type). A Release image would fit bank 1 alone, a Debug
 * (-O0) one does not. Flash the ELF or HEX, never one .bin (it would span the hole).
 * Saved data lives on the W25Q128, so no flash sector is reserved for it.
 *
 * RAM (the MDMA reads only the display's chunk buffers, in .bss, cleaned
 * from the D-cache before each transfer; otherwise placement is by size and
 * speed only):
 *   DTCM   128 KB  .dtcm: the FreeRTOS heap (every task stack) and
 *                  PLATFORM_FAST_RAM; then the newlib heap, which CubeMX's
 *                  sysmem.c grows up to the main stack at the top
 *   AXI    512 KB  .data, .bss (including the plot and clean graph frames)
 *   D2     288 KB  .ram_d2: the LVGL heap and the display frame (NOLOAD,
 *                  clocks enabled by Board_EarlyInit)
 */

ENTRY(Reset_Handler)

MEMORY
{
  FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
  FLASH2 (rx)  : ORIGIN = 0x08100000, LENGTH = 512K
  DTCM   (rw)  : ORIGIN = 0x20000000, LENGTH = 128K
  RAM    (rw)  : ORIGIN = 0x24000000, LENGTH = 512K
  RAM_D2 (rw)  : ORIGIN = 0x30000000, LENGTH = 288K
}

/* Initial stack pointer 16 bytes below the end of DTCM: the ROM bootloader's
 * jump (dfu-util ":leave") fails if it is at the very end [IC_GUIDE §1
 * Gotchas "USB DFU"; AN2606 Table 146]. The main stack only serves main()
 * before the scheduler starts, and interrupts. */
_estack = ORIGIN(DTCM) + LENGTH(DTCM) - 16;
_Min_Stack_Size = 0x1000;
_Min_Heap_Size  = 0x1000;   /* newlib malloc (printf of doubles): the least it gets */

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  /* Bank 2 first in the script, so these input sections land here and not in
   * the generic .text/.rodata below. Matched by object path. */
  .bank2 :
  {
    . = ALIGN(4);
    *lvgl/src/*(.text .text* .rodata .rodata*)
    . = ALIGN(4);
  } >FLASH2

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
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

  .ARM.extab (READONLY) : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM (READONLY) :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array (READONLY) :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH
  .init_array (READONLY) :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH
  .fini_array (READONLY) :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  _sidata = LOADADDR(.data);
  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    *(.RamFunc)
    *(.RamFunc*)
    . = ALIGN(4);
    _edata = .;
  } >RAM AT> FLASH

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
  } >RAM

  /* Zeroed by Board_EarlyInit(), not the startup code. */
  .dtcm (NOLOAD) :
  {
    . = ALIGN(8);
    __dtcm_start__ = .;
    *(.dtcm)
    *(.dtcm*)
    . = ALIGN(8);
    __dtcm_end__ = .;
  } >DTCM

  /* Kept through a system reset, never zeroed: the DFU request word
   * (board_boot.c), read before the startup code's first write. */
  .noinit (NOLOAD) :
  {
    . = ALIGN(4);
    *(.noinit)
    *(.noinit*)
    . = ALIGN(4);
  } >DTCM

  /* newlib heap: from here up to the main stack (Core/Src/sysmem.c). */
  ._user_heap_stack (NOLOAD) :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >DTCM

  /* Not zeroed: only buffers that are written before they are read. */
  .ram_d2 (NOLOAD) :
  {
    . = ALIGN(8);
    *(.ram_d2)
    *(.ram_d2*)
  } >RAM_D2

  ASSERT(ADDR(._user_heap_stack) + SIZEOF(._user_heap_stack) <= _estack,
         "DTCM: no room for the newlib heap and the main stack")

  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
