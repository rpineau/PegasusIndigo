# Makefile for libPegasusIndigo

CC = gcc
CFLAGS = -fPIC -Wall -Wextra -O2 -g -DSB_LINUX_BUILD -I. -I./../../
CPPFLAGS = -fPIC -Wall -Wextra -O2 -g -DSB_LINUX_BUILD -I. -I./../../
LDFLAGS = -shared -lstdc++
RM = rm -f
STRIP = strip
TARGET_LIB = libPegasusIndigo.so

SRCS = main.cpp x2filterwheel.cpp PegasusIndigo.cpp
OBJS = $(SRCS:.cpp=.o)

.PHONY: all
all: ${TARGET_LIB}

$(TARGET_LIB): $(OBJS)
	$(CC) ${LDFLAGS} -o $@ $^
	$(STRIP) $@ >/dev/null 2>&1  || true

$(SRCS:.cpp=.d):%.d:%.cpp
	$(CC) $(CFLAGS) $(CPPFLAGS) -MM $< >$@

# Optional: stable /dev/ttyPegasusIndigo name for the wheel (Linux)
.PHONY: udev-install
udev-install:
	sudo install -m 644 99-pegasus-indigo.rules /etc/udev/rules.d/
	sudo udevadm control --reload-rules
	sudo udevadm trigger --subsystem-match=tty --action=add
	sudo udevadm settle
	ls -l /dev/ttyPegasusIndigo*

.PHONY: clean
clean:
	${RM} ${TARGET_LIB} ${OBJS} *.d
