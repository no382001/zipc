#include <string.h>

#include "unify.h"
#include "zip.h"

static bool atom(zip_machine_t *m, const char *name, word_t *w) {
  uint32_t index;
  if (m->atoms == NULL ||
      zip_intern(m, name, strlen(name), false, &index) == ATOM_FULL) {
    if (m->error == NULL)
      m->error = "no room for an atom in an error term";
    return false;
  }
  *w = MAKE_ATOM(index);
  return true;
}

// Interned up front, since a full trail could not record an atom added later.
void zip_intern_error_atoms(zip_machine_t *m) {
  static const char *const names[] = {
      "error",
      "instantiation_error",
      "type_error",
      "evaluable",
      "existence_error",
      "procedure",
      "representation_error",
      "evaluation_error",
      "resource_error",
      "syntax_error",
      "/",
      ".",
      "call",
      "list",
      "integer",
      "atom",
      "atoms",
      "number",
      "callable",
      "character_code",
      "memory",
      "int_overflow",
      "illegal_number",
      "global_stack",
      "local_stack",
      "trail",
      "domain_error",
      "order",
  };
  uint32_t index;
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    zip_atom_intern(m->atoms, names[i], strlen(names[i]), false, &index);
}

static bool structure(zip_machine_t *m, const char *name, uint8_t arity,
                      const word_t *arguments, word_t *w) {
  word_t f;
  if (!atom(m, name, &f))
    return false;
  word_t *p = new_global(m, (size_t)arity + 1);
  if (p == NULL)
    return false;
  p[0] = MAKE_FUNCTOR(ATOM_INDEX(f), arity);
  memcpy(p + 1, arguments, arity * sizeof *arguments);
  *w = MAKE_COMPOUND(p);
  return true;
}

static bool indicator(zip_machine_t *m, word_t name, uint8_t arity, word_t *w) {
  word_t arguments[2] = {name, MAKE_INTEGER(arity)};
  return structure(m, "/", 2, arguments, w);
}

// The built-ins whose names start with $ run call/1, so they report as call/1.
static bool context(zip_machine_t *m, word_t *w) {
  const zip_procedure_t *p = m->builtin;
  if (p == NULL) {
    word_t *v = new_global(m, 1);
    if (v == NULL)
      return false;
    *v = MAKE_REFERENCE(v);
    *w = MAKE_REFERENCE(v);
    return true;
  }
  const char *name = p->name[0] == '$' ? "call" : p->name;
  uint8_t arity = p->name[0] == '$' ? 1 : p->arity;
  word_t n;
  return atom(m, name, &n) && indicator(m, n, arity, w);
}

static bool throw_formal(zip_machine_t *m, word_t formal) {
  word_t arguments[2] = {formal, 0};
  if (context(m, &arguments[1]) &&
      structure(m, "error", 2, arguments, &m->ball))
    return false;
  m->ball = 0;
  return false;
}

static bool throw_formal1(zip_machine_t *m, const char *kind,
                          const char *what) {
  word_t w, formal;
  if (!atom(m, what, &w) || !structure(m, kind, 1, &w, &formal))
    return false;
  return throw_formal(m, formal);
}

static bool throw_formal2(zip_machine_t *m, const char *kind, const char *what,
                          word_t culprit) {
  word_t arguments[2] = {0, culprit}, formal;
  if (!atom(m, what, &arguments[0]) ||
      !structure(m, kind, 2, arguments, &formal))
    return false;
  return throw_formal(m, formal);
}

bool zip_throw(zip_machine_t *m, word_t ball) {
  m->ball = ball;
  return false;
}

bool zip_instantiation_error(zip_machine_t *m) {
  word_t formal;
  return atom(m, "instantiation_error", &formal) && throw_formal(m, formal);
}

bool zip_type_error(zip_machine_t *m, const char *type, word_t culprit) {
  return throw_formal2(m, "type_error", type, culprit);
}

static bool term_indicator(zip_machine_t *m, word_t t, word_t *pi) {
  word_t name = t;
  uint8_t arity = 0;
  if (TAG(t) == TAG_COMPOUND) {
    word_t *p = POINTER(t);
    if (IS_FUNCTOR(p[0])) {
      name = MAKE_ATOM(FUNCTOR_ATOM(p[0]));
      arity = (uint8_t)FUNCTOR_ARITY(p[0]);
    } else if (!atom(m, ".", &name)) {
      return false;
    } else {
      arity = 2;
    }
  }
  return indicator(m, name, arity, pi);
}

bool zip_evaluable_error(zip_machine_t *m, word_t culprit) {
  word_t pi;
  return term_indicator(m, culprit, &pi) && zip_type_error(m, "evaluable", pi);
}

// The context is the missing procedure too, as in Scryer Prolog.
bool zip_existence_error(zip_machine_t *m, word_t goal) {
  word_t pi;
  if (!term_indicator(m, goal, &pi))
    return false;
  word_t arguments[2] = {0, pi}, formal;
  if (!atom(m, "procedure", &arguments[0]) ||
      !structure(m, "existence_error", 2, arguments, &formal))
    return false;
  arguments[0] = formal;
  if (!structure(m, "error", 2, arguments, &m->ball))
    m->ball = 0;
  return false;
}

bool zip_domain_error(zip_machine_t *m, const char *domain, word_t culprit) {
  return throw_formal2(m, "domain_error", domain, culprit);
}

bool zip_representation_error(zip_machine_t *m, const char *what) {
  return throw_formal1(m, "representation_error", what);
}

bool zip_evaluation_error(zip_machine_t *m, const char *what) {
  return throw_formal1(m, "evaluation_error", what);
}

bool zip_resource_error(zip_machine_t *m, const char *what) {
  return throw_formal1(m, "resource_error", what);
}

bool zip_syntax_error(zip_machine_t *m, const char *what) {
  return throw_formal1(m, "syntax_error", what);
}
