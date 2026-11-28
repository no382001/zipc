#pragma once

#include "zip.h"

#define UNIFY_DEPTH 256

static inline word_t *new_global(zip_machine_t *m, size_t count) {
  word_t *end = m->global_stack + ZIP_GLOBAL_STACK_WORDS;
  if (end - ZIP_GLOBAL_RESERVE - m->global_top < (ptrdiff_t)count &&
      (!m->reserve_open || end - m->global_top < (ptrdiff_t)count)) {
    m->overflow = ZIP_OVERFLOW_GLOBAL;
    return NULL;
  }
  word_t *p = m->global_top;
  m->global_top += count;
  return p;
}

static inline bool is_local(const zip_machine_t *m, const word_t *p) {
  return p >= m->local_stack && p < m->local_stack + ZIP_LOCAL_STACK_WORDS;
}

static inline bool older_than_choice(const zip_machine_t *m, const word_t *p) {
  word_t *b = m->backtrack_frame;
  return b != NULL &&
         (is_local(m, p) ? p < b : p < (word_t *)b[FRAME_GLOBAL_MARK]);
}

// After a cut, drops the trail entries made since the newest remaining choice
// point for variables no older than it
static inline void tidy_trail(zip_machine_t *m) {
  word_t **from = m->backtrack_frame != NULL
                      ? (word_t **)m->backtrack_frame[FRAME_TRAIL_MARK]
                      : m->trail;
  word_t **to = from;
  for (word_t **p = from; p < m->trail_top; p++)
    if (older_than_choice(m, *p) ||
        (*p == &m->atom_mark && m->backtrack_frame != NULL))
      *to++ = *p;
  m->trail_top = to;
}

static inline bool bind(zip_machine_t *m, word_t *variable, word_t value) {
  *variable = value;
  if (older_than_choice(m, variable)) {
    // Every push stops at this boundary, so == is enough, and >= is slower.
    if (m->trail_top == m->trail + ZIP_TRAIL_WORDS - ZIP_TRAIL_RESERVE) {
      m->overflow = ZIP_OVERFLOW_TRAIL;
      return false;
    }
    *m->trail_top++ = variable;
  }
  return true;
}

static inline bool unify(zip_machine_t *m, word_t a, word_t b) {
  word_t pending[2 * UNIFY_DEPTH];
  size_t n = 0;

  for (;;) {
    a = zip_dereference(a);
    b = zip_dereference(b);
    if (a != b) {
      if (TAG(a) == TAG_REFERENCE && TAG(b) == TAG_REFERENCE) {
        bool la = is_local(m, POINTER(a)), lb = is_local(m, POINTER(b));
        if (la != lb ? lb : POINTER(a) < POINTER(b)) {
          if (!bind(m, POINTER(b), a))
            return false;
        } else if (!bind(m, POINTER(a), b)) {
          return false;
        }
      } else if (TAG(a) == TAG_REFERENCE) {
        if (!bind(m, POINTER(a), b))
          return false;
      } else if (TAG(b) == TAG_REFERENCE) {
        if (!bind(m, POINTER(b), a))
          return false;
      } else if (TAG(a) == TAG_COMPOUND && TAG(b) == TAG_COMPOUND) {
        word_t *pa = POINTER(a), *pb = POINTER(b);
        size_t first = 0, size = 2;
        if (IS_FUNCTOR(pa[0]) || IS_FUNCTOR(pb[0])) {
          if (pa[0] != pb[0])
            return false;
          first = 1;
          size = FUNCTOR_ARITY(pa[0]) + 1;
        }
        if (2 * (size - first - 1) > 2 * UNIFY_DEPTH - n) {
          m->error = "unify: term nested too deeply";
          return false;
        }
        for (size_t i = size - 1; i > first; i--) {
          pending[n++] = pa[i];
          pending[n++] = pb[i];
        }
        a = pa[first];
        b = pb[first];
        continue;
      } else {
        return false;
      }
    }
    if (n == 0)
      return true;
    b = pending[--n];
    a = pending[--n];
  }
}
