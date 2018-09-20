CC	= cc
CFLAGS	= -W -Wall -Wno-sign-compare -O2 -g
LDFLAGS	=
ifneq (,$(findstring Windows,$(shell $(CC) $(CFLAGS) -E platform.c)))
O	= obj
X	= .exe
else
O	= o
X	=
endif

.SUFFIXES:
.SUFFIXES: .c .$(O) $(X) .s .S .asm .i

PROGS = abcwrite$(X) abcread$(X) deinter$(X) abctext$(X)

all : $(PROGS)

.c.$(O):
	$(CC) $(CFLAGS) -c -o $@ $<

abcwrite$(X): abcwrite.$(O) util.$(O) formats.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

abcread$(X): abcread.$(O) util.$(O) formats.$(O) windir.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

abctext$(X): deinter.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

deinter$(X): deinter.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

clean:
	rm -f $(PROGS) *.$(O) *~
