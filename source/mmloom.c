// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 virtualgrub39

#include "mmlang.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
    const mml_token *tokens;
    size_t index;
} mml_parser_context;

/* Helpers */

static bool
mml_string_view_to_unicode (mml_string_view view, int32_t *out_codepoint)
{
    if (view.data == NULL || view.length == 0 || out_codepoint == NULL) { return false; }

    unsigned char first = (unsigned char)view.data[0];
    int32_t codepoint;
    size_t expected_bytes;

    if ((first & 0x80) == 0x00)
    {
        // 1-byte sequence (0xxxxxxx)
        codepoint = first;
        expected_bytes = 1;
    }
    else if ((first & 0xE0) == 0xC0)
    {
        // 2-byte sequence (110xxxxx)
        codepoint = first & 0x1F;
        expected_bytes = 2;
    }
    else if ((first & 0xF0) == 0xE0)
    {
        // 3-byte sequence (1110xxxx)
        codepoint = first & 0x0F;
        expected_bytes = 3;
    }
    else if ((first & 0xF8) == 0xF0)
    {
        // 4-byte sequence (11110xxx)
        codepoint = first & 0x07;
        expected_bytes = 4;
    }
    else
    {
        return false;
    }

    if (view.length != expected_bytes) { return false; }

    for (size_t i = 1; i < expected_bytes; i++)
    {
        unsigned char byte = (unsigned char)view.data[i];

        if ((byte & 0xC0) != 0x80) { return false; }

        codepoint = (codepoint << 6) | (byte & 0x3F);
    }

    if ((expected_bytes == 2 && codepoint < 0x80) || (expected_bytes == 3 && codepoint < 0x800)
        || (expected_bytes == 4 && codepoint < 0x10000))
    {
        return false;
    }

    if (codepoint >= 0xD800 && codepoint <= 0xDFFF) { return false; }

    if (codepoint > 0x10FFFF) { return false; }

    *out_codepoint = codepoint;
    return true;
}

static mml_token_kind
peek (const mml_parser_context *ctx)
{
    assert (ctx != NULL);
    assert (ctx->tokens != NULL);

    return ctx->tokens[ctx->index].kind;
}

static mml_token
advance (mml_parser_context *ctx)
{
    assert (ctx != NULL);
    assert (ctx->tokens != NULL);

    mml_token t = ctx->tokens[ctx->index];
    if (t.kind != MML_TOKEN_EOF) ctx->index += 1;
    return t;
}

static const mml_token *
expect (mml_parser_context *ctx, mml_token_kind kind)
{
    assert (ctx != NULL);
    assert (ctx->tokens != NULL);

    const mml_token *t = ctx->tokens + ctx->index;
    if (t->kind != kind)
    {
        fprintf (stderr, "mml: error: invalid token kind in position %zu:%zu: expected %s, got %s \"%.*s\"\n",
                 t->view.line, t->view.column, mml_token_kind_strings[kind], mml_token_kind_strings[t->kind],
                 (int)t->view.length, t->view.data);
        return NULL;
    }

    advance (ctx);

    return t;
}

static bool
is_track_end (mml_parser_context *ctx)
{
    mml_token_kind kind = peek (ctx);
    return (kind == MML_TOKEN_EOF || kind == MML_TOKEN_SCOLON);
}

static bool
is_definition_end (mml_parser_context *ctx)
{
    mml_token_kind kind = peek (ctx);
    return (kind == MML_TOKEN_EOF || kind == MML_TOKEN_RBRACE);
}

static bool
is_loop_body_end (mml_parser_context *ctx)
{
    mml_token_kind kind = peek (ctx);
    return (kind == MML_TOKEN_EOF || kind == MML_TOKEN_RBRACKET || kind == MML_TOKEN_COLON);
}

static bool
is_loop_end (mml_parser_context *ctx)
{
    mml_token_kind kind = peek (ctx);
    return (kind == MML_TOKEN_EOF || kind == MML_TOKEN_RBRACKET);
}

/* Forward declarations */

static mml_node *mml_parse_note (mml_parser_context *ctx);
static mml_node *mml_parse_action (mml_parser_context *ctx);
static mml_node *mml_parse_command (mml_parser_context *ctx);
static mml_node *mml_parse_loop (mml_parser_context *ctx);
static mml_node *mml_parse_expansion (mml_parser_context *ctx);
static mml_node *mml_parse_chord (mml_parser_context *ctx);
static mml_node *mml_parse_action (mml_parser_context *ctx);
static mml_node *mml_parse_definition (mml_parser_context *ctx);
static mml_node *mml_parse_track (mml_parser_context *ctx);

void mml_node_array_free (mml_node_array *array);

bool mml_number_from_token (mml_token token, mml_number_t *out_num);
mml_node *mml_note (char pitch, int8_t acc, mml_number_t len, uint8_t dots, bool tie);

mml_node *mml_chord (void);
void mml_chord_body_append (mml_node *chord, char pitch, int8_t acc);
void mml_chord_params (mml_node *chord, mml_number_t len, uint8_t dots, bool tie);

mml_node *mml_command (int cmd);
void mml_command_value (mml_node *cmd, mml_number_t val);

mml_node *mml_loop (void);
void mml_loop_body_append (mml_node *loop, mml_node *node);
void mml_loop_tail_append (mml_node *loop, mml_node *node);
void mml_loop_repeats (mml_node *loop, mml_number_t repeats);

mml_node *mml_definition (mml_string_view identifier);
void mml_definition_append (mml_node *definition, mml_node *node);

mml_node *mml_expansion (mml_string_view identifier);

mml_node *mml_track (void);
mml_node *mml_song (void);
void mml_container_append (mml_node *container, mml_node *node);

void mml_node_location (mml_node *node, size_t line, size_t column);
void mml_node_location_from_token (mml_node *node, mml_token token);

/* Public API */

mml_node *
mml_parse (const mml_token *tokens)
{
    if (tokens == NULL) return NULL;

    mml_parser_context ctx = {
        .tokens = tokens,
        .index = 0,
    };

    mml_node *song = mml_song ();

    while (peek (&ctx) != MML_TOKEN_EOF)
    {
        mml_node *track = mml_parse_track (&ctx);
        if (!track)
        {
            mml_node_free (song);
            return NULL;
        }
        mml_container_append (song, track);
        if (peek (&ctx) == MML_TOKEN_SCOLON) advance (&ctx);
    }

    return song;
}

void
mml_node_free (mml_node *node)
{
    assert (node != NULL);

    switch (node->kind)
    {
    case MML_NODE_COMMAND:
    case MML_NODE_NOTE: break;
    case MML_NODE_CHORD: mml_da_free (&node->as.chord.notes); break;
    case MML_NODE_LOOP:
        mml_node_array_free (&node->as.loop.body);
        mml_node_array_free (&node->as.loop.tail);
        break;
    case MML_NODE_DEFINITION:
        mml_node_array_free (&node->as.definition.body);
        free (node->as.definition.identifier);
        break;
    case MML_NODE_EXPANSION: free (node->as.expansion.identifier); break;
    case MML_NODE_TRACK:
    case MML_NODE_SONG: mml_node_array_free (&node->as.container); break;
    }

    free (node);
}

/* Private API */

static mml_node *
mml_parse_note (mml_parser_context *ctx)
{
    if (peek (ctx) != MML_TOKEN_NOTE) return NULL;

    mml_token pitchtok = advance (ctx);

    char pitch = pitchtok.view.data[0];

    int8_t acc = 0;
    if (peek (ctx) == MML_TOKEN_PLUS)
    {
        advance (ctx);
        acc += 1;
    }
    else if (peek (ctx) == MML_TOKEN_MINUS)
    {
        advance (ctx);
        acc -= 1;
    }

    mml_number_t length = 0;
    if (peek (ctx) == MML_TOKEN_NUMBER)
    {
        mml_token numtok = advance (ctx);
        if (!mml_number_from_token (numtok, &length)) return NULL;
    }

    size_t dots = 0;
    while (peek (ctx) == MML_TOKEN_DOT)
    {
        advance (ctx);
        dots += 1;
    }

    if (dots > UINT8_MAX)
    {
        fprintf (stderr, "mml: error: invalid note in position %zu:%zu: too many dots (max 255)\n", pitchtok.view.line,
                 pitchtok.view.column);
        return NULL;
    }

    bool tie = false;
    if (peek (ctx) == MML_TOKEN_AMP)
    {
        advance (ctx);
        tie = true;
    }

    mml_node *note = mml_note (pitch, acc, length, dots, tie);
    mml_node_location_from_token (note, pitchtok);

    return note;
}

static mml_node *
mml_parse_command (mml_parser_context *ctx)
{
    if (peek (ctx) != MML_TOKEN_COMMAND) return NULL;

    mml_token cmdtok = advance (ctx);

    int cmd;
    if (!mml_string_view_to_unicode (cmdtok.view, &cmd)) return NULL;

    mml_node *cmdnode = mml_command (cmd);

    if (peek (ctx) == MML_TOKEN_NUMBER)
    {
        mml_token argtok = advance (ctx);
        mml_number_t arg;

        if (!mml_number_from_token (argtok, &arg))
        {
            mml_node_free (cmdnode);
            return NULL;
        }

        mml_command_value (cmdnode, arg);
    }

    mml_node_location_from_token (cmdnode, cmdtok);

    return cmdnode;
}

static mml_node *
mml_parse_loop (mml_parser_context *ctx)
{
    if (peek (ctx) != MML_TOKEN_LBRACKET) return NULL;

    mml_token loopstart = advance (ctx); // for marking location :3

    mml_node *loop = mml_loop ();

    while (!is_loop_body_end (ctx))
    {
        mml_node *action = mml_parse_action (ctx);
        if (!action)
        {
            mml_node_free (loop);
            return NULL;
        }
        mml_loop_body_append (loop, action);
    }

    if (peek (ctx) != MML_TOKEN_COLON) goto no_tail;

    advance (ctx);

    while (!is_loop_end (ctx))
    {
        mml_node *action = mml_parse_action (ctx);
        if (!action)
        {
            mml_node_free (loop);
            return NULL;
        }
        mml_loop_body_append (loop, action);
    }

no_tail:
    if (!expect (ctx, MML_TOKEN_RBRACKET))
    {
        mml_node_free (loop);
        return NULL;
    }

    const mml_token *itertok = expect (ctx, MML_TOKEN_NUMBER);
    if (!itertok)
    {
        mml_node_free (loop);
        return NULL;
    }

    mml_number_t iters;
    if (!mml_number_from_token (*itertok, &iters))
    {
        mml_node_free (loop);
        return NULL;
    }

    mml_loop_repeats (loop, iters);

    mml_node_location_from_token (loop, loopstart);
    return loop;
}

static mml_node *
mml_parse_expansion (mml_parser_context *ctx)
{
    if (peek (ctx) != MML_TOKEN_EXPANSION) return NULL;
    mml_token identok = advance (ctx);

    mml_string_view identifier = identok.view;
    identifier.column += 1;
    identifier.length -= 1;
    identifier.data += 1;

    if (identifier.length == 0)
    {
        fprintf (stderr, "mml: error: invalid expansion in position %zu:%zu: empty macro name is not allowed\n",
                 identok.view.line, identok.view.column);
        return NULL;
    }

    mml_node *expansion = mml_expansion (identifier);
    mml_node_location_from_token (expansion, identok);

    return expansion;
}

static mml_node *
mml_parse_chord (mml_parser_context *ctx)
{
    if (peek (ctx) != MML_TOKEN_LPAREN) return NULL;
    mml_token chordtok = advance (ctx);

    mml_node *chord = mml_chord ();

    while (peek (ctx) == MML_TOKEN_NOTE)
    {
        mml_token notetok = advance (ctx);

        int8_t acc = 0;
        if (peek (ctx) == MML_TOKEN_PLUS)
        {
            advance (ctx);
            acc += 1;
        }
        else if (peek (ctx) == MML_TOKEN_MINUS)
        {
            advance (ctx);
            acc -= 1;
        }

        mml_chord_body_append (chord, notetok.view.data[0], acc);
    }

    if (!expect (ctx, MML_TOKEN_RPAREN))
    {
        mml_node_free (chord);
        return NULL;
    }

    mml_number_t length = 0;
    if (peek (ctx) == MML_TOKEN_NUMBER)
    {
        mml_token lentok = advance (ctx);
        if (!mml_number_from_token (lentok, &length))
        {
            mml_node_free (chord);
            return NULL;
        }
    }

    size_t dots = 0;
    while (peek (ctx) == MML_TOKEN_DOT)
    {
        advance (ctx);
        dots += 1;
    }

    if (dots > UINT8_MAX)
    {
        fprintf (stderr, "mml: error: invalid note in position %zu:%zu: too many dots (max 255)\n", chordtok.view.line,
                 chordtok.view.column);
        mml_node_free (chord);

        return NULL;
    }

    bool tie = false;
    if (peek (ctx) == MML_TOKEN_AMP)
    {
        advance (ctx);
        tie = true;
    }

    mml_chord_params (chord, length, dots, tie);
    mml_node_location_from_token (chord, chordtok);

    return chord;
}

static mml_node *
mml_parse_action (mml_parser_context *ctx)
{
    mml_node *node = NULL;

    if ((node = mml_parse_note (ctx)) != NULL) return node;
    if ((node = mml_parse_command (ctx)) != NULL) return node;
    if ((node = mml_parse_loop (ctx)) != NULL) return node;
    if ((node = mml_parse_expansion (ctx)) != NULL) return node;
    if ((node = mml_parse_chord (ctx)) != NULL) return node;

    mml_token t = advance (ctx);

    fprintf (stderr, "mml: error: unexpected token in position %zu:%zu: %s \"%.*s\"\n", t.view.line, t.view.column,
             mml_token_kind_strings[t.kind], (int)t.view.length, t.view.data);
    return NULL;
}

static mml_node *
mml_parse_definition (mml_parser_context *ctx)
{
    const mml_token *identok = expect (ctx, MML_TOKEN_DEFINITION);
    if (!identok) return NULL;

    mml_string_view identifier = identok->view;
    identifier.column += 1;
    identifier.length -= 1;
    identifier.data += 1;

    if (identifier.length == 0)
    {
        fprintf (stderr, "mml: error: invalid definition in position %zu:%zu: empty macro name is not allowed\n",
                 identok->view.line, identok->view.column);
        return NULL;
    }

    if (!expect (ctx, MML_TOKEN_LBRACE)) return NULL;

    mml_node *definition = mml_definition (identifier);

    while (!is_definition_end (ctx))
    {
        mml_node *action = mml_parse_action (ctx);
        if (!action)
        {
            mml_node_free (definition);
            return NULL;
        }
        mml_definition_append (definition, action);
    }

    if (!expect (ctx, MML_TOKEN_RBRACE))
    {
        mml_node_free (definition);
        return NULL;
    }

    mml_node_location_from_token (definition, *identok);

    return definition;
}

static mml_node *
mml_parse_track (mml_parser_context *ctx)
{
    mml_node *track = mml_track ();

    while (!is_track_end (ctx))
    {
        mml_token_kind kind = peek (ctx);

        mml_node *node;

        if (kind == MML_TOKEN_DEFINITION)
            node = mml_parse_definition (ctx);
        else
            node = mml_parse_action (ctx);

        if (!node)
        {
            mml_node_free (track);
            return NULL;
        }
        mml_container_append (track, node);
    }

    return track;
}

mml_node *
mml_definition (mml_string_view identifier)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_DEFINITION;

    char *id = malloc (identifier.length + 1);
    assert (id != NULL);

    memcpy (id, identifier.data, identifier.length);
    id[identifier.length] = '\0';

    node->as.definition.identifier = id;
    node->as.definition.body = (mml_node_array){ 0 };

    return node;
}

void
mml_definition_append (mml_node *definition, mml_node *node)
{
    assert (definition != NULL);
    assert (node != NULL);
    assert (definition->kind == MML_NODE_DEFINITION);

    mml_da_append (&definition->as.definition.body, node);
}

mml_node *
mml_track (void)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_TRACK;
    node->as.container = (mml_node_array){ 0 };

    return node;
}

mml_node *
mml_song (void)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_SONG;
    node->as.container = (mml_node_array){ 0 };

    return node;
}

void
mml_container_append (mml_node *container, mml_node *node)
{
    assert (container != NULL);
    assert (node != NULL);

    mml_da_append (&container->as.container, node);
}

void
mml_node_array_free (mml_node_array *array)
{
    for (size_t i = 0; i < array->length; ++i)
    {
        mml_node *node = array->items[i];
        mml_node_free (node);
    }
    mml_da_free (array);
}

bool
mml_number_from_token (mml_token token, mml_number_t *out_num)
{
    assert (out_num != NULL);
    if (token.kind != MML_TOKEN_NUMBER) return false;

    char buffer[32];
    size_t length = token.view.length;
    const char *src = token.view.data;

    if (length > sizeof (buffer) - 1)
    {
        fprintf (stderr, "mml: error: invalid number in position %zu:%zu: number string is too long\n", token.view.line,
                 token.view.column);
        return false;
    }

    memcpy (buffer, src, length);
    buffer[length] = '\0';

    char *endptr = NULL;
    unsigned long val = strtoul (buffer, &endptr, 10);

    assert (*endptr == '\0');

    *out_num = val;
    return true;
}

mml_node *
mml_note (char pitch, int8_t acc, mml_number_t len, uint8_t dots, bool tie)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_NOTE;
    node->as.note = (struct mml_node_note){
        .pitch = pitch,
        .accidental = acc,
        .length = len,
        .dots = dots,
        .tie = tie,
    };

    return node;
}

void
mml_node_location_from_token (mml_node *node, mml_token token)
{
    assert (node != NULL);

    node->line = token.view.line;
    node->column = token.view.column;
}

void
mml_loop_body_append (mml_node *loop, mml_node *node)
{
    assert (loop != NULL);
    assert (node != NULL);

    mml_da_append (&loop->as.loop.body, node);
}

void
mml_loop_tail_append (mml_node *loop, mml_node *node)
{
    assert (loop != NULL);
    assert (node != NULL);

    mml_da_append (&loop->as.loop.tail, node);
}

void
mml_loop_repeats (mml_node *loop, mml_number_t repeats)
{
    assert (loop != NULL);
    loop->as.loop.repeat_count = repeats;
}

mml_node *
mml_loop (void)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_LOOP;
    node->as.loop.body = (mml_node_array){ 0 };
    node->as.loop.tail = (mml_node_array){ 0 };
    node->as.loop.repeat_count = 0;

    return node;
}

mml_node *
mml_expansion (mml_string_view identifier)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    char *id = malloc (identifier.length + 1);
    assert (id != NULL);

    memcpy (id, identifier.data, identifier.length);
    id[identifier.length] = '\0';

    node->kind = MML_NODE_EXPANSION;
    node->as.expansion.identifier = id;

    return node;
}

mml_node *
mml_command (int cmd)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_COMMAND;
    node->as.command.command = cmd;
    node->as.command.has_value = false;

    return node;
}

void
mml_command_value (mml_node *cmd, mml_number_t val)
{
    assert (cmd != NULL);
    assert (cmd->kind == MML_NODE_COMMAND);

    cmd->as.command.has_value = true;
    cmd->as.command.value = val;
}

mml_node *
mml_chord (void)
{
    mml_node *node = calloc (1, sizeof (mml_node));
    assert (node != NULL);

    node->kind = MML_NODE_CHORD;
    node->as.chord = (struct mml_node_chord){ 0 };

    return node;
}

void
mml_chord_body_append (mml_node *chord, char pitch, int8_t acc)
{
    assert (chord != NULL);
    assert (chord->kind == MML_NODE_CHORD);

    struct mml_chord_note note = { pitch, acc };

    mml_da_append (&chord->as.chord.notes, note);
}

void
mml_chord_params (mml_node *chord, mml_number_t len, uint8_t dots, bool tie)
{
    assert (chord != NULL);
    assert (chord->kind == MML_NODE_CHORD);

    chord->as.chord.length = len;
    chord->as.chord.dots = dots;
    chord->as.chord.tie = tie;
}
