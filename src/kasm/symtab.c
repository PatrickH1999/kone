#include "symtab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *xstrdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (!p) {
        perror("kasm: malloc");
        exit(EXIT_FAILURE);
    }
    memcpy(p, s, n);
    return p;
}

void symtab_init(SymTab *t) {
    *t = (SymTab){0};
}

void symtab_free(SymTab *t) {
    for (size_t i = 0; i < t->len; i++)
        free(t->items[i].name);
    free(t->items);
    free(t->slots);
    symtab_init(t);
}

static uint64_t hash(const char *s) { // FNV-1a
    uint64_t h = 14695981039346656037u;
    while (*s)
        h = (h ^ (unsigned char)*s++) * 1099511628211u;
    return h;
}

// The slot holding name, or the empty slot where it belongs.
static size_t *symtab_slot(const SymTab *t, const char *name) {
    const size_t mask = t->nslots - 1;
    for (size_t i = (size_t)hash(name) & mask;; i = (i + 1) & mask) {
        size_t *slot = &t->slots[i];
        if (*slot == 0 || strcmp(t->items[*slot - 1].name, name) == 0)
            return slot;
    }
}

static void *xrealloc(void *p, size_t n) {
    p = realloc(p, n);
    if (!p) {
        perror("kasm: realloc");
        exit(EXIT_FAILURE);
    }
    return p;
}

static void symtab_rehash(SymTab *t, size_t nslots) {
    free(t->slots);
    t->slots = xrealloc(NULL, nslots * sizeof *t->slots);
    memset(t->slots, 0, nslots * sizeof *t->slots);
    t->nslots = nslots;
    for (size_t i = 0; i < t->len; i++)
        *symtab_slot(t, t->items[i].name) = i + 1;
}

void symtab_put(SymTab *t, const char *name, uint16_t value) {
    if (2 * (t->len + 1) > t->nslots)
        symtab_rehash(t, t->nslots ? 2 * t->nslots : 64);
    size_t *slot = symtab_slot(t, name);
    if (*slot) {
        t->items[*slot - 1].value = value;
        return;
    }
    if (t->len == t->cap) {
        t->cap = t->cap ? t->cap * 2 : 16;
        t->items = xrealloc(t->items, t->cap * sizeof *t->items);
    }
    t->items[t->len].name = xstrdup(name);
    t->items[t->len].value = value;
    *slot = ++t->len;
}

int symtab_get(const SymTab *t, const char *name, uint16_t *out) {
    if (t->nslots == 0) return 0;
    const size_t *slot = symtab_slot(t, name);
    if (*slot == 0) return 0;
    *out = t->items[*slot - 1].value;
    return 1;
}
