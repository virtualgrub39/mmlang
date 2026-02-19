// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 virtualgrub39

#include "mmlang.h"

#include <assert.h>
#include <stdio.h>

char *
mml_read_all (const char *path)
{
    if (path == NULL) return NULL;

    FILE *mmlf = fopen (path, "rb");
    if (!mmlf)
    {
        perror ("mml: Failed to open file for reading");
        return NULL;
    }

    fseek (mmlf, 0, SEEK_END);
    long len = ftell (mmlf);
    fseek (mmlf, 0, SEEK_SET);

    char *bytes = malloc (len * sizeof *bytes + 1);

    if (fread (bytes, sizeof *bytes, len, mmlf) != (unsigned long)len)
    {
        perror ("mml: Failed to read from file");
        free (bytes);
        return NULL;
    }

    bytes[len] = 0;

    return bytes;
}

static void
print_indent (int depth)
{
    for (int i = 0; i < depth; i++) { printf ("  "); }
}

const char *progname;

static void
mml_node_print_internal (const mml_node *node, int depth)
{
    if (!node)
    {
        print_indent (depth);
        printf ("(null)\n");
        return;
    }

    print_indent (depth);
    printf ("[%s:%zu:%zu] ", progname, node->line, node->column);

    switch (node->kind)
    {
    case MML_NODE_NOTE:
        printf ("Note: pitch='%c', accidental=%d, length=%hu, dots=%u, tie=%s\n", node->as.note.pitch,
                node->as.note.accidental, node->as.note.length, node->as.note.dots,
                node->as.note.tie ? "true" : "false");
        break;

    case MML_NODE_CHORD:
        printf ("Chord: length=%hu, dots=%u, tie=%s\n", node->as.chord.length, node->as.chord.dots,
                node->as.chord.tie ? "true" : "false");
        print_indent (depth + 1);
        printf ("notes: [");
        for (size_t i = 0; i < node->as.chord.notes.length; i++)
        {
            if (i > 0) printf (", ");
            printf ("%c", node->as.chord.notes.items[i].pitch);
            if (node->as.chord.notes.items[i].accidental != 0)
            {
                printf ("%+d", node->as.chord.notes.items[i].accidental);
            }
        }
        printf ("]\n");
        break;

    case MML_NODE_COMMAND:
        printf ("Command: cmd=%d", node->as.command.command);
        if (node->as.command.has_value) { printf (", value=%hu", node->as.command.value); }
        printf ("\n");
        break;

    case MML_NODE_LOOP:
        printf ("Loop: repeat_count=%hu\n", node->as.loop.repeat_count);
        if (node->as.loop.body.length > 0)
        {
            print_indent (depth + 1);
            printf ("body: (%zu items)\n", node->as.loop.body.length);
            for (size_t i = 0; i < node->as.loop.body.length; i++)
            {
                mml_node_print_internal (node->as.loop.body.items[i], depth + 2);
            }
        }
        if (node->as.loop.tail.length > 0)
        {
            print_indent (depth + 1);
            printf ("tail: (%zu items)\n", node->as.loop.tail.length);
            for (size_t i = 0; i < node->as.loop.tail.length; i++)
            {
                mml_node_print_internal (node->as.loop.tail.items[i], depth + 2);
            }
        }
        break;

    case MML_NODE_DEFINITION:
        printf ("Definition: identifier='%s'\n", node->as.definition.identifier);
        if (node->as.definition.body.length > 0)
        {
            print_indent (depth + 1);
            printf ("body: (%zu items)\n", node->as.definition.body.length);
            for (size_t i = 0; i < node->as.definition.body.length; i++)
            {
                mml_node_print_internal (node->as.definition.body.items[i], depth + 2);
            }
        }
        break;

    case MML_NODE_EXPANSION: printf ("Expansion: identifier='%s'\n", node->as.expansion.identifier); break;

    case MML_NODE_TRACK:
        printf ("Track: (%zu items)\n", node->as.container.length);
        for (size_t i = 0; i < node->as.container.length; i++)
        {
            mml_node_print_internal (node->as.container.items[i], depth + 1);
        }
        break;

    case MML_NODE_SONG:
        printf ("Song: (%zu items)\n", node->as.container.length);
        for (size_t i = 0; i < node->as.container.length; i++)
        {
            mml_node_print_internal (node->as.container.items[i], depth + 1);
        }
        break;

    default: printf ("Unknown node kind: %d\n", node->kind); break;
    }
}

void
mml_node_print (const mml_node *node)
{
    mml_node_print_internal (node, 0);
}

int
main (int argc, char *argv[])
{
    if (argc == 1)
    {
        printf ("usage: %s <path>\n", argv[0]);
        return 1;
    }

    progname = argv[1];

    char *source = mml_read_all (progname);
    if (!source) return 1;

    mml_token *tokens = mml_tokenize (source, 0);
    assert (tokens != NULL);

    for (mml_token *t = tokens; t->kind != MML_TOKEN_EOF; t++)
    {
        printf ("%s:%zu:%zu [%d] {%.*s}\n", progname, t->view.line, t->view.column, t->kind, (int)t->view.length,
                t->view.data);
    }

    mml_node *song = mml_parse (tokens);
    if (song)
    {
        printf ("parsed successfully!\n");
        mml_node_print (song);
        mml_node_free (song);
    }
    else
    {
        mml_error e = mml_error_get ();
        fprintf (stderr, "mml: %s:%zu:%zu: %s\n", progname, e.line, e.column, e.what);
    }

    free (tokens);
    free (source);
    return 0;
}
