#
# This processes the assembly files to the format that we need for
# our C program
#

Z80ASM	= z80asm
PERL	= perl

.SUFFIXES:
.SUFFIXES: .c .h .o .i .s .asm .bin .lis .lst .def .map .sym

all:	bac80.c bac80r.c bac800.c

.PRECIOUS: %.bin %.map
%.bin %.map: %.asm
	$(Z80ASM) -b -g -l -m -s $<

%.c %.h: %.bin %.map mkcsrc.pl
	$(PERL) mkcsrc.pl $* $*.bin $*.map $*.c $*.h

clean:
	rm -f *.c *.h *.o *.lis *.lst *.def *.map *.sym *.bak *~

