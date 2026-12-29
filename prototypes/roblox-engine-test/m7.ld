MEMORY { FLASH (rx): ORIGIN = 0x00000000, LENGTH = 4M  RAM (rwx): ORIGIN = 0x20000000, LENGTH = 4M  XRAM (rwx): ORIGIN = 0x60000000, LENGTH = 8M }
ENTRY(Reset_Handler)
SECTIONS {
 .text : { KEEP(*(.vec)) *(.text*) *(.rodata*) KEEP(*(.init)) KEEP(*(.fini)) . = ALIGN(8); } >FLASH
 .init_array : { __init_array_start = .; KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .; } >FLASH
 .ARM.extab : { *(.ARM.extab*) } >FLASH
 .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } >FLASH
 _sidata = LOADADDR(.data);
 .data : { _sdata = .; *(.data*) . = ALIGN(8); _edata = .; } >RAM AT>FLASH
 .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(8); _ebss = .; } >RAM
 _estack = ORIGIN(RAM)+LENGTH(RAM);
 _heap0 = ORIGIN(XRAM); _heap1 = ORIGIN(XRAM)+LENGTH(XRAM);
}
