# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 virtualgrub39

CFLAGS += -Wall -Wextra -Wno-unused-variable
CFLAGS += -std=c23
CFLAGS += -O2
CFLAGS += -ggdb

MODULES = mmlexer.o mmparser.o mmerror.o

all: mmlab libmm.so libmm.a

%.o: source/%.c source/mmlang.h
	$(CC) -o $@ -c -fpic $(CFLAGS) $<

mmlab: $(MODULES) source/mmlab.c
	$(CC) -o $@ $(CFLAGS) $^

libmm.so: $(MODULES)
	$(CC) -o $@ -shared $^ 

libmm.a: $(MODULES)
	$(AR) rcs $@ $^

clean:
	$(RM) *.o mmlab

.PHONY: all clean
