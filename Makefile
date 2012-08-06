CC	= cc
CFLAGS	= -W -Wall -Wno-sign-compare -O0 -g
LDFLAGS	=
ifneq (,$(findstring _NT,$(shell uname -s)))
O	= obj
X	= .exe
else
O	= o
X	=
endif

all : abcwrite$(X) abcread$(X)

.c.$(O):
	$(CC) $(CFLAGS) -c -o $@ $<

abcwrite$(X): abcwrite.$(O) util.$(O) formats.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

abcread$(X): abcread.$(O) util.$(O) formats.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

clean:
	rm -f abcwrite$(X) abcread$(X) *.$(O) *~
