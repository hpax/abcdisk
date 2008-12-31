CC	= cc
CFLAGS	= -O -g
LDFLAGS	=
ifneq (,$(findstring _NT,$(shell uname -s)))
O	= obj
X	= .exe
else
O	= o
X	=
endif

all : abcwrite$(X)

abcwrite$(X): abcwrite.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

clean:
	rm -f abcwrite$(X) *.$(O) *~
