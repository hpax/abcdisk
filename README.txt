For any program, type "program --help" for usage instructions.

Converting linked Z80 programs
------------------------------

Link a Z80 ELF executable with GNU ld's -q (--emit-relocs), and pass it
directly to bin2abc. Do not strip the symbol table or relocation sections.
For example, from the repository root:

    z80-none-elf-ld -q -T asm/src/z80.ld -o hello.elf hello.o
    bin2abc --bac80 -o hello.bac hello.elf
    bin2abc --bac800 -o hello.bac hello.elf

ELF input supplies the entry point, initialized sections, BSS size and
relocations. Use --elf-pic only if a BAC executable without retained
relocations is known to be movable. --abs and --bas use the ELF's linked
addresses without rebasing. Raw binary, Intel HEX, and legacy .reloc files
remain supported; --binary disables ELF detection.

A BAC application keeps code and read-only data in the loaded BASIC
file. On every RUN it copies the original .data to a live allocation at
HEAP and clears .bss. The resident and writable sections must each form
a separate address range. Do not link PC-relative branches or precomputed
address differences across those ranges. Resident alignment is limited to
16 bytes on ABC80 and byte alignment on ABC800; writable alignment is
honored on both.

Use --driver for a one-time installation at the bottom of memory. The
driver retains the ELF's relative layout and writable state and reserves
its memory by advancing BOFA (ABC80) or BOTTOM (ABC800). It is not rebased
when BASIC moves or reruns the loader.
