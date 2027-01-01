# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the 8271 : reading, writing, formatting, its results, and its times.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/i8271test
	build/i8271test

build/i8271test: i8271test.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ i8271test.c ../src/i8271.c

clean:
	rm -rf build

.PHONY: test clean
