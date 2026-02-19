// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 virtualgrub39

#include "mmlang.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

mml_error mml_errno;

mml_error
mml_error_get (void)
{
    return mml_errno;
}

void
mml_error_set (size_t line, size_t column, const char *fmt, ...)
{
    va_list args;
    va_start (args);

    mml_errno.line = line;
    mml_errno.column = column;

    vsnprintf (mml_errno.what, MML_MAX_ERROR_LEN, fmt, args);

    va_end (args);
}

void
mml_error_clear (void)
{
    memset (mml_errno.what, 0, MML_MAX_ERROR_LEN);
    sprintf (mml_errno.what, "Success");
    mml_errno.line = 0;
    mml_errno.column = 0;
}
