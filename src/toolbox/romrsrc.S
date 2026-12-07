/* Ninefold's built-in resources (build/ROM.rsrc, made by tools/mkrom.py),
 * carried in the kernel image like a Mac's ROM resources. */
    .section .rodata.rom_rsrc, "a"
    .balign 16
    .global rom_rsrc_start
    .global rom_rsrc_end
rom_rsrc_start:
    .incbin ROM_RSRC
rom_rsrc_end:
