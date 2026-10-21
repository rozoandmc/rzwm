CC = cc

PREFIX = /usr/local

LIBS = -lX11 -lXinerama -lXcursor

CPPFLAGS = -D_DEFAULT_SOURCE -D_XOPEN_SOURCE=700
CFLAGS = -std=c99 -pedantic -Wall -Wextra -O2 ${CPPFLAGS} -I/usr/X11R6/include
LDFLAGS = ${LIBS} -L/usr/X11R6/lib

SRC = rzwm.c parser.c utils.c
HDR = common.h parser.h utils.h
OUT = rzwm

all: ${SRC} ${HDR}
	${CC} ${SRC} ${CFLAGS} ${LDFLAGS} -o ${OUT} ${LDFLAGS}

clean:
	rm -rf ${OUT} tests/rzwm_test

install: all
	mkdir -p ${DESTDIR}${PREFIX}/bin
	cp -f ${OUT} ${DESTDIR}${PREFIX}/bin/
	chmod 755 ${DESTDIR}${PREFIX}/bin/rzwm
	mkdir -p ${DESTDIR}${PREFIX}/share
	cp -f default_rzwmrc ${DESTDIR}${PREFIX}/share/rzwmrc

uninstall:
	rm -f ${DESTDIR}${PREFIX}/bin/rzwm \
	      ${DESTDIR}${PREFIX}/share/rzwmrc

compile_flags:
	rm -f compile_flags.txt
	for f in ${CFLAGS}; do echo $$f >> compile_flags.txt; done

test: ${SRC} ${HDR}
	${CC} tests/test_workspace.c tests/stub/stub_x.c parser.c utils.c \
		-std=c99 -pedantic -Wall -Wextra -g -O0 ${CPPFLAGS} \
		-DRZWM_TEST_DIR=\"$(CURDIR)\" \
		-Itests/stub -I/usr/X11R6/include \
		${LDFLAGS} -o tests/rzwm_test ${LDFLAGS}
	./tests/rzwm_test

.PHONY: all clean install uninstall compile_flags test

