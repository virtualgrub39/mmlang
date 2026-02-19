# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 virtualgrub39

CFLAGS += -Wall -Wextra -Wno-unused-variable
CFLAGS += -std=c23
# CFLAGS += -O2
CFLAGS += -ggdb

all: mmlab

mmlexer.o: source/mmlexer.c source/mmlang.h
	$(CC) -c -o $@ $(CFLAGS) $<

mmloom.o: source/mmloom.c source/mmlang.h
	$(CC) -c -o $@ $(CFLAGS) $<

mmlab: mmlexer.o mmloom.o source/mmlab.c
	$(CC) -o $@ $(CFLAGS) $^
