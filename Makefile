CC	= cc
CFLAGS	= -W -Wall -Wno-sign-compare -O2 -g
LDFLAGS	=
ifneq (,$(findstring _NT,$(shell uname -s)))
O	= obj
X	= .exe
else
O	= o
X	=
endif

PROGS = abcwrite$(X) abcread$(X) deinter$(X) abctext$(X)

all : $(PROGS)

.c.$(O):
	$(CC) $(CFLAGS) -c -o $@ $<

abcwrite$(X): abcwrite.$(O) util.$(O) formats.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

abcread$(X): abcread.$(O) util.$(O) formats.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

deinter$(X): deinter.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

clean:
	rm -f $(PROGS) *.$(O) *~
