# Override CROSS and WINDRES if using an extracted/private MinGW toolchain.
CROSS ?= x86_64-w64-mingw32-g++
WINDRES ?= x86_64-w64-mingw32-windres
HOST_CXX ?= g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE
LDLIBS = -lhid -lsetupapi -lcomctl32 -lcomdlg32 -lshell32 -lgdi32 -luser32
HEADERS = src/protocol.hpp src/profile.hpp src/hid.hpp src/tables.hpp src/selftest.hpp
.PHONY: all test clean
all: dist/AtlasWindows.exe

build dist:
	mkdir -p "$@"

build/atlas.res: src/atlas.rc src/atlas.manifest | build
	$(WINDRES) --preprocessor=$(CROSS) --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -Isrc src/atlas.rc -O coff -o $@

dist/AtlasWindows.exe: src/main.cpp $(HEADERS) build/atlas.res | dist
	$(CROSS) $(CXXFLAGS) -municode -mwindows -static -static-libgcc -static-libstdc++ src/main.cpp build/atlas.res -o $@ $(LDLIBS)

build/protocol-test: tests/protocol_test.cpp src/selftest.hpp src/protocol.hpp src/profile.hpp src/tables.hpp | build
	$(HOST_CXX) -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc tests/protocol_test.cpp -o $@

test: build/protocol-test
	./build/protocol-test

clean:
	rm -rf build dist
