OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)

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

		. = ALIGN(4);
		__init_array_start = .;
		KEEP(*(.init_array.* .ctors.*))
		KEEP(*(.init_array .ctors))
		__init_array_end = .;

		*(.rodata .rodata.* .gnu.linkonce.r.*)
		*(.data .data.* .gnu.linkonce.d.*)
		. = ALIGN(8);
		__image_end = .;
	}

	.bss (NOLOAD) : {
		__bss_start = .;
		*(.bss .bss.* .gnu.linkonce.b.*) *(COMMON)
		. = ALIGN(8);
		__bss_end = .;
	}

	__image_size = __image_end - __image_start;
	__bss_size   = __bss_end - __bss_start;

	/* picolibc sbrk / malloc icin */
	__heap_start = __bss_end;
	_end         = __bss_end;
	__heap_end   = RAM_END - 0x4000; /* son 16 KB MMU TTB icin */

	__stack_top    = EXTRA_START;
	__stack_bottom = EXTRA_START + EXTRA_SIZE;

	ASSERT(__bss_end - IMAGE_START <= IMAGE_SIZE, "image overflow")

	/DISCARD/ : { *(.ARM.exidx* .ARM.extab*) }
} 
