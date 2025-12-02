# eisenshower - Eisenhower matrix viewer
# See LICENSE file for copyright and license details.

PREFIX = /usr/local

X11INC = /usr/include/X11
X11LIB = /usr/lib/X11

FREETYPEINC = /usr/include/freetype2

INCS = -I${X11INC} -I${FREETYPEINC}
LIBS = -L${X11LIB} -lX11 -lXft -lfontconfig

CFLAGS = -std=c99 -pedantic -Wall -Os ${INCS}
LDFLAGS = ${LIBS}

CC = cc

SRC = eisenshower.c
OBJ = ${SRC:.c=.o}

all: eisenshower

.c.o:
	${CC} -c ${CFLAGS} $<

eisenshower: ${OBJ}
	${CC} -o $@ ${OBJ} ${LDFLAGS}

clean:
	rm -f eisenshower ${OBJ}

install: eisenshower
	mkdir -p ${DESTDIR}${PREFIX}/bin
	cp -f eisenshower ${DESTDIR}${PREFIX}/bin
	chmod 755 ${DESTDIR}${PREFIX}/bin/eisenshower

uninstall:
	rm -f ${DESTDIR}${PREFIX}/bin/eisenshower

.PHONY: all clean install uninstall
