#
# This processes the assembly files to the format that we need for
# our C program
#

Z80ASM	= z80asm
PERL	= perl

.SUFFIXES:
.SUFFIXES: .c .h .o .i .s .asm .bin .lis .lst .def .map .sym

INFILES := $(wildcard *.asm)
OUTC    := $(patsubst %.asm,%.c,$(INFILES))
OUTH    := $(patsubst %.asm,%.h,$(INFILES))
COMMONH := asmsrc.h

OUTFILES := $(OUTC) $(OUTH) $(COMMONH)

all:	$(OUTFILES)

$(COMMONH): $(OUTH)
	: $(COMMONH) generated as side effect

.PRECIOUS: %.bin %.map
%.bin %.map: %.asm
	$(Z80ASM) -b -g -l -m -s $<

%.c %.h: %.bin %.map mkcsrc.pl
	$(PERL) mkcsrc.pl $* $*.bin $*.map $*.c $*.h $(COMMONH)

clean:
	rm -f *.o *.lis *.lst *.def *.sym

spotless: clean
	rm -f *.c *.h *.bin *.map *.bak *~
