CC	= cc
CFLAGS	= -W -Wall -O2 -g
LDFLAGS	=
ifneq (,$(findstring _NT,$(shell uname -s)))
O	= obj
X	= .exe
else
O	= o
X	=
endif

all : abcwrite$(X)

.c.$(O):
	$(CC) $(CFLAGS) -c -o $@ $<

abcwrite$(X): abcwrite.$(O) util.$(O)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

clean:
	rm -f abcwrite$(X) *.$(O) *~
