CFLAGS ?= -O2 -g
CFLAGS += -Wall -Wextra -Wno-unused-parameter -std=gnu11
PREFIX ?= $(HOME)/.local
build/kongx: src/main.c src/profile.c src/profile.h
	mkdir -p build
	$(CC) $(CFLAGS) src/main.c src/profile.c -o $@ $(shell pkg-config --cflags --libs gtk+-3.0)
install: build/kongx
	install -Dm755 $< "$(PREFIX)/bin/kongx"
	install -Dm644 kongx.svg "$(PREFIX)/share/icons/hicolor/scalable/apps/kongx.svg"
	mkdir -p "$(PREFIX)/share/applications"
	sed 's|@PREFIX@|$(PREFIX)|g' kongx.desktop.in > "$(PREFIX)/share/applications/kongx.desktop"
test: build/kongx
	sh tests/smoke.sh
.PHONY: install test
