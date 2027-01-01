# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the 6847 : what each mode reads, its pixels, and its colours.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/mc6847test
	build/mc6847test

build/mc6847test: mc6847test.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ mc6847test.c ../src/mc6847.c

clean:
	rm -rf build

.PHONY: test clean
