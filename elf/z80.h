#ifndef ELF_Z80_H
#define ELF_Z80_H

#include "elf/elf32.h"

/* Processor specific flags for the ELF header e_flags field.  */
#define EF_Z80_MACH_Z80      0x01
#define EF_Z80_MACH_Z180     0x02
#define EF_Z80_MACH_R800     0x03
#define EF_Z80_MACH_EZ80_Z80 0x04
#define EF_Z80_MACH_EZ80_ADL 0x84
#define EF_Z80_MACH_GBZ80    0x05
#define EF_Z80_MACH_Z80N     0x06
#define EF_Z80_MACH_MSK      0xff

/* Relocations.  */
#define R_Z80_NONE               0
#define R_Z80_8                  1
#define R_Z80_8_DIS              2
#define R_Z80_8_PCREL            3
#define R_Z80_16                 4
#define R_Z80_24                 5
#define R_Z80_32                 6
#define R_Z80_BYTE0              7
#define R_Z80_BYTE1              8
#define R_Z80_BYTE2              9
#define R_Z80_BYTE3             10
#define R_Z80_WORD0             11
#define R_Z80_WORD1             12
#define R_Z80_16_BE             13

#endif /* ELF_Z80_H */
