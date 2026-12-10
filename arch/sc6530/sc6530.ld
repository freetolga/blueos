OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)

PROVIDE(IMAGE_START = 0x34000000);
IMAGE_START = 0x34000000;
IMAGE_SIZE  = 0x300000;   /* 3 MB */
RAM_END     = 0x34400000; /* 4 MB PSRAM (veya cihaz RAM boyutuna gore) */

EXTRA_START = 0x40000000;
EXTRA_SIZE  = 0x9000;     /* 36 KB IRAM stack */

ENTRY(_start)
SECTIONS {

    .text IMAGE_START : {
		__image_start = .;
		*(.text._start) *(.text .text.*)
		*(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx)
		*(.iplt)

		. = ALIGN(4);
		__init_array_start = .;
		KEEP(*(.init_array.* .ctors.*))
		KEEP(*(.init_array .ctors))
		__init_array_end = .;

		*(.rodata .rodata.* .gnu.linkonce.r.*)
		*(.data.rel.ro .data.rel.ro.*)
		*(.got .got.*)
		*(.igot.plt)
		*(.data .data.* .gnu.linkonce.d.*)
		*(.tdata .tdata.*)
		. = ALIGN(8);
	}

	.rel.dyn : {
		*(.rel.iplt)
		*(.rel.dyn)
		. = ALIGN(8);
		__image_end = .;
	}

	__image_size = __image_end - __image_start;

   	.bss (NOLOAD) : {
		__bss_start = .;
		*(.bss .bss.* .gnu.linkonce.b.*) *(COMMON)
		. = ALIGN(8);
		__bss_end = .;
	}



    /* picolibc sbrk / malloc icin RAM bolgesi icinde heap */
	__heap_start = ALIGN(8);
	_end         = __heap_start;
	__heap_end   = (RAM_END - 0x4000) & ~7; /* son 16 KB MMU TTB icin */

	__stack_top    = EXTRA_START;
	__stack_bottom = EXTRA_START + EXTRA_SIZE;

    /DISCARD/ : {
        *(.ARM.exidx* .ARM.extab*)
        *(.comment)
        *(.ARM.attributes)
        *(.debug_*)
    }
} 
