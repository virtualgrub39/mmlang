// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 virtualgrub39

#ifndef MMLANG_H
#define MMLANG_H
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define MML_DA_INIT_CAPACITY 32

#define mml_da_reserve(da, new_cap)                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if ((new_cap) > (da)->capacity)                                                                                \
        {                                                                                                              \
            if ((da)->capacity == 0) (da)->capacity = MML_DA_INIT_CAPACITY;                                            \
            while ((new_cap) > (da)->capacity) (da)->capacity *= 2;                                                    \
            (da)->items = realloc ((da)->items, (da)->capacity * sizeof (*(da)->items));                               \
        }                                                                                                              \
    } while (0)

#define mml_da_append(da, item)                                                                                        \
    do                                                                                                                 \
    {                                                                                                                  \
        mml_da_reserve ((da), (da)->length + 1);                                                                       \
        (da)->items[(da)->length++] = (item);                                                                          \
    } while (0)

#define mml_da_append_many(da, new_items, count)                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        mml_da_reserve ((da), (da)->length + (count));                                                                 \
        memcpy ((da)->items + (da)->length, (new_items), (count) * sizeof (*(da)->items));                             \
        (da)->length += (count);                                                                                       \
    } while (0)

#define mml_da_free(da)                                                                                                \
    do { free ((da)->items); } while (0)

typedef uint16_t mml_number_t;

typedef struct
{
    const char *data;
    size_t length;
    size_t line, column;
} mml_string_view;

#define TOKEN_KINDS                                                                                                    \
    X (NUMBER)                                                                                                         \
    X (EXPANSION)                                                                                                      \
    X (DEFINITION)                                                                                                     \
    X (COMMAND)                                                                                                        \
    X (NOTE)                                                                                                           \
    X (PLUS)                                                                                                           \
    X (MINUS)                                                                                                          \
    X (DOT)                                                                                                            \
    X (SCOLON)                                                                                                         \
    X (LBRACKET)                                                                                                       \
    X (RBRACKET)                                                                                                       \
    X (COLON)                                                                                                          \
    X (LBRACE)                                                                                                         \
    X (RBRACE)                                                                                                         \
    X (LPAREN)                                                                                                         \
    X (RPAREN)                                                                                                         \
    X (AMP)                                                                                                            \
    X (UNKNOWN)                                                                                                        \
    X (EOF)

#define X(n) MML_TOKEN_##n,
typedef enum
{
    TOKEN_KINDS
} mml_token_kind;
#undef X

#define X(n) [MML_TOKEN_##n] = #n,
static const char *mml_token_kind_strings[] = { TOKEN_KINDS };
#undef X

typedef struct
{
    mml_token_kind kind;
    mml_string_view view;
} mml_token;

#define NODE_KINDS                                                                                                     \
    X (NOTE)                                                                                                           \
    X (CHORD)                                                                                                          \
    X (COMMAND)                                                                                                        \
    X (LOOP)                                                                                                           \
    X (DEFINITION)                                                                                                     \
    X (EXPANSION)                                                                                                      \
    X (TRACK)                                                                                                          \
    X (SONG)

#define X(n) MML_NODE_##n,
typedef enum
{
    NODE_KINDS
} mml_node_kind;
#undef X

#define X(n) [MML_NODE_##n] = #n,
static const char *mml_node_kind_strings[] = { NODE_KINDS };
#undef X

struct mml_node;
typedef struct mml_node mml_node;

typedef struct
{
    struct mml_node **items;
    size_t length, capacity;
} mml_node_array;

struct mml_node_note
{
    char pitch;
    int8_t accidental;
    mml_number_t length;
    uint8_t dots;
    bool tie;
};

struct mml_chord_note
{
    char pitch;
    int8_t accidental;
};

struct mml_node_chord
{
    struct
    {
        struct mml_chord_note *items;
        size_t length, capacity;
    } notes;

    mml_number_t length;
    uint8_t dots;
    bool tie;
};

struct mml_node_command
{
    int command;
    mml_number_t value;
    bool has_value;
};

struct mml_node_loop
{
    mml_node_array body;
    mml_node_array tail;
    mml_number_t repeat_count;
};

struct mml_node_definition
{
    char *identifier;
    mml_node_array body;
};

struct mml_node_expansion
{
    char *identifier;
};

struct mml_node
{
    mml_node_kind kind;
    union
    {
        struct mml_node_note note;
        struct mml_node_chord chord;
        struct mml_node_command command;
        struct mml_node_loop loop;
        struct mml_node_definition definition;
        struct mml_node_expansion expansion;
        mml_node_array container; // track & song
    } as;
    size_t line, column;
};

#define MML_MAX_ERROR_LEN 256

typedef struct
{
    char what[MML_MAX_ERROR_LEN];
    size_t line, column;
} mml_error;

extern mml_error mml_errno;

void mml_error_set (size_t line, size_t column, const char *fmt, ...);
void mml_error_clear (void);
mml_error mml_error_get (void);

mml_token *mml_tokenize (const char *source, size_t length);
mml_node *mml_parse (const mml_token *tokens);
void mml_node_free (mml_node *node);

#endif
