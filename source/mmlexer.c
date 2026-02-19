// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 virtualgrub39

#include "mmlang.h"

#include <assert.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static int
utf8_char_len (unsigned char c)
{
    if ((c & 0x80) == 0) return 1;    /* ASCII (0xxxxxxx) */
    if ((c & 0xE0) == 0xC0) return 2; /* 2-byte (110xxxxx) */
    if ((c & 0xF0) == 0xE0) return 3; /* 3-byte (1110xxxx) */
    if ((c & 0xF8) == 0xF0) return 4; /* 4-byte (11110xxx) */
    return 1;                         /* Fallback (invalid or continuation byte) */
}

static bool
is_space (char c)
{
    return isspace (c);
}

static bool
is_digit (char c)
{
    return isdigit (c);
}

static bool
is_ident_char (char c)
{
    unsigned char uc = (unsigned char)c;
    return isalnum (uc) || (uc >= 0x80) || uc == '_';
}

static bool
is_newline (char c)
{
    return c == '\r' || c == '\n';
}

typedef struct
{
    size_t offset, size;
    const char *data;
    size_t line, column;
} mmlexer;

static void
advance (mmlexer *lexer, size_t n_bytes)
{
    size_t processed = 0;

    while (processed < n_bytes && lexer->offset < lexer->size)
    {
        unsigned char c = lexer->data[lexer->offset];
        size_t char_len = utf8_char_len (c);

        if (processed + char_len > n_bytes) break;

        if (c == '\n')
        {
            lexer->line++;
            lexer->column = 1;
        }
        else if (c == '\r')
        {
            if (lexer->offset + 1 > lexer->size || lexer->data[lexer->offset + 1] != '\n')
            {
                lexer->line++;
                lexer->column = 1;
            }
        }
        else
            lexer->column++;

        lexer->offset += char_len;
        processed += char_len;
    }
}

static void
skip_whitespace (mmlexer *lexer)
{
    while (lexer->offset < lexer->size)
    {
        char c = lexer->data[lexer->offset];
        if (!is_space (c)) break;

        advance (lexer, 1);
    }
}

static void
skip_comment (mmlexer *lexer)
{
    if (lexer->data[lexer->offset] != '%') return;

    while (lexer->offset < lexer->size && !is_newline (lexer->data[lexer->offset]))
    {
        size_t len = utf8_char_len (lexer->data[lexer->offset]);

        if (lexer->offset + len > lexer->size) { len = lexer->size - lexer->offset; }

        advance (lexer, len);
    }
}

static mml_token
read_next_mml_token (mmlexer *lexer)
{
    size_t u8char_len;
    mml_token tok;

    assert (lexer != NULL);

    for (;;)
    {
        skip_whitespace (lexer);
        if (lexer->offset < lexer->size && lexer->data[lexer->offset] == '%')
            skip_comment (lexer);
        else
            break;
    }

    size_t offset = lexer->offset;

    if (offset == lexer->size)
    {
        return (mml_token){ MML_TOKEN_EOF,
                            {
                                NULL,
                                0,
                                lexer->line,
                                lexer->column,
                            } };
    }

    u8char_len = utf8_char_len (lexer->data[offset]);
    if (offset + u8char_len > lexer->size) u8char_len = lexer->size - offset;

    tok.kind = MML_TOKEN_UNKNOWN;

    tok.view = (mml_string_view){
        .data = lexer->data + lexer->offset,
        .length = u8char_len,
        .line = lexer->line,
        .column = lexer->column,
    };

    switch (lexer->data[offset])
    {
    case 'a' ... 'g':
    case 'r': tok.kind = MML_TOKEN_NOTE; break;
    case 'o':
    case '<':
    case '>':
    case 'l':
    case 'v':
    case 't': tok.kind = MML_TOKEN_COMMAND; break;
    case '+': tok.kind = MML_TOKEN_PLUS; break;
    case '-': tok.kind = MML_TOKEN_MINUS; break;
    case '.': tok.kind = MML_TOKEN_DOT; break;
    case ';': tok.kind = MML_TOKEN_SCOLON; break;
    case '}': tok.kind = MML_TOKEN_RBRACE; break;
    case '{': tok.kind = MML_TOKEN_LBRACE; break;
    case ']': tok.kind = MML_TOKEN_RBRACKET; break;
    case '[': tok.kind = MML_TOKEN_LBRACKET; break;
    case '(': tok.kind = MML_TOKEN_LPAREN; break;
    case ')': tok.kind = MML_TOKEN_RPAREN; break;
    case '&': tok.kind = MML_TOKEN_AMP; break;
    case ':': tok.kind = MML_TOKEN_COLON; break;

    case '@': {
        size_t length = 1;
        char c = lexer->data[offset + length];
        while (offset + length < lexer->size && is_ident_char (c))
        {
            length += 1;
            c = lexer->data[offset + length];
        }

        tok.kind = MML_TOKEN_EXPANSION;
        tok.view.length = length;

        break;
    }

    case '!': {
        size_t length = 1;
        char c = lexer->data[offset + length];
        while (offset + length < lexer->size && is_ident_char (c) && !is_space (c) && c != '{')
        {
            length += 1;
            c = lexer->data[offset + length];
        }

        tok.kind = MML_TOKEN_DEFINITION;
        tok.view.length = length;

        break;
    }

    default: {
        if (is_digit (lexer->data[offset]))
        {
            size_t length = 0;
            char c = lexer->data[offset + length];
            while (offset + length < lexer->size && is_digit (c))
            {

                length += 1;
                c = lexer->data[offset + length];
            }

            tok.kind = MML_TOKEN_NUMBER;
            tok.view.length = length;

            break;
        }
    }
    }

    advance (lexer, tok.view.length);

    return tok;
}

mml_token *
mml_tokenize (const char *source, size_t length)
{
    mml_error_clear ();

    if (!source)
    {
        mml_error_set (0, 0, "No source provided");
        return NULL;
    }
    if (length == 0) length = strlen (source);

    mml_token t;
    mmlexer lexer = {
        .data = source,
        .offset = 0,
        .size = length,
        .line = 1,
        .column = 1,
    };

    struct
    {
        mml_token *items;
        size_t capacity, length;
    } mml_tokens = { 0 };

    for (;;)
    {
        t = read_next_mml_token (&lexer);
        mml_da_append (&mml_tokens, t);
        if (t.kind == MML_TOKEN_EOF) break;
    }

    return mml_tokens.items;
}
