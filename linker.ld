/* CachyOS 32-bit x86 Linker Script */
ENTRY(_start)

SECTIONS
{
    /* Load the kernel at 1 MiB physical address */
    . = 0x00100000;

    _kernel_start = .;

    /* Multiboot2 header must appear within the first 32 KiB, 8-byte aligned */
    .multiboot2 ALIGN(8) :
    {
        KEEP(*(.multiboot2))
    }

    .text ALIGN(4096) :
    {
        _text_start = .;
        *(.text .text.*)
        _text_end = .;
    }

    .rodata ALIGN(4096) :
    {
        _rodata_start = .;
        *(.rodata .rodata.*)
        _rodata_end = .;
    }

    .data ALIGN(4096) :
    {
        _data_start = .;
        *(.data .data.*)
        _data_end = .;
    }

    .bss ALIGN(4096) :
    {
        _bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        _bss_end = .;
    }

    . = ALIGN(4096);
    _kernel_end = .;
}
