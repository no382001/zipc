#include <stdint.h>
#include <string.h>

#include "unify.h"
#include "zip.h"

#define TEXT_BYTES 1024

typedef enum { TEXT_OK, TEXT_PARTIAL, TEXT_ERROR } text_status_t;

static size_t utf8_encode(uint32_t c, char *out) {
  if (c < 0x80) {
    out[0] = (char)c;
    return 1;
  }
  if (c < 0x800) {
    out[0] = (char)(0xC0 | c >> 6);
    out[1] = (char)(0x80 | (c & 0x3F));
    return 2;
  }
  if (c < 0x10000) {
    out[0] = (char)(0xE0 | c >> 12);
    out[1] = (char)(0x80 | (c >> 6 & 0x3F));
    out[2] = (char)(0x80 | (c & 0x3F));
    return 3;
  }
  out[0] = (char)(0xF0 | c >> 18);
  out[1] = (char)(0x80 | (c >> 12 & 0x3F));
  out[2] = (char)(0x80 | (c >> 6 & 0x3F));
  out[3] = (char)(0x80 | (c & 0x3F));
  return 4;
}

static uint32_t utf8_decode(const char **p) {
  const uint8_t *s = (const uint8_t *)*p;
  uint32_t c = s[0];
  size_t n = c >= 0xF0 && c < 0xF8 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
  if (c >= 0xF8)
    n = 1;
  for (size_t i = 1; i < n; i++)
    if ((s[i] & 0xC0) != 0x80)
      n = 1;
  if (n > 1) {
    c &= 0x3F >> (n - 1);
    for (size_t i = 1; i < n; i++)
      c = c << 6 | (s[i] & 0x3F);
  }
  *p += n;
  return c;
}

static text_status_t list_text(zip_machine_t *m, word_t t, char *text,
                               size_t *length) {
  word_t list = t;
  size_t n = 0;
  for (;;) {
    t = zip_dereference(t);
    if (t == ATOM_NIL)
      break;
    if (TAG(t) == TAG_REFERENCE)
      return TEXT_PARTIAL;
    if (TAG(t) != TAG_COMPOUND || IS_STRUCTURE(t)) {
      zip_type_error(m, "list", list);
      return TEXT_ERROR;
    }
    word_t c = zip_dereference(POINTER(t)[0]);
    if (TAG(c) == TAG_REFERENCE)
      return TEXT_PARTIAL;
    if (TAG(c) != TAG_INTEGER) {
      zip_type_error(m, "integer", c);
      return TEXT_ERROR;
    }
    intptr_t code = INTEGER_VALUE(c);
    if (code <= 0 || code > 0x10FFFF) {
      zip_representation_error(m, "character_code");
      return TEXT_ERROR;
    }
    if (TEXT_BYTES - n < 5) {
      zip_resource_error(m, "memory");
      return TEXT_ERROR;
    }
    n += utf8_encode((uint32_t)code, text + n);
    t = POINTER(t)[1];
  }
  text[n] = '\0';
  *length = n;
  return TEXT_OK;
}

static bool unify_codes(zip_machine_t *m, word_t t, const char *text) {
  size_t n = 0;
  for (const char *p = text; *p != '\0'; n++)
    utf8_decode(&p);
  if (n == 0)
    return unify(m, t, ATOM_NIL);
  word_t *cells = new_global(m, 2 * n);
  if (cells == NULL)
    return false;
  const char *p = text;
  for (size_t i = 0; i < n; i++) {
    cells[2 * i] = MAKE_INTEGER(utf8_decode(&p));
    cells[2 * i + 1] = i + 1 < n ? MAKE_COMPOUND(&cells[2 * i + 2]) : ATOM_NIL;
  }
  return unify(m, t, MAKE_COMPOUND(cells));
}

static void format_integer(intptr_t v, char *text) {
  uintptr_t u = v < 0 ? (uintptr_t)0 - (uintptr_t)v : (uintptr_t)v;
  char digits[24];
  int n = 0;
  do {
    digits[n++] = (char)('0' + u % 10);
    u /= 10;
  } while (u);
  if (v < 0)
    *text++ = '-';
  while (n)
    *text++ = digits[--n];
  *text = '\0';
}

static bool is_layout(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' ||
         c == '\f';
}

static int digit_value(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z')
    return c - 'A' + 10;
  return 99;
}

static bool parse_integer(zip_machine_t *m, const char *text, word_t *value) {
  const char *p = text;
  while (is_layout(*p))
    p++;
  bool negative = *p == '-';
  if (negative)
    p++;
  if (digit_value(*p) > 9)
    return zip_syntax_error(m, "illegal_number");

  uintptr_t u = 0;
  bool fits = true;
  if (p[0] == '0' && p[1] == '\'') {
    p += 2;
    if (p[0] == '\'' && p[1] == '\'')
      p++;
    else if (*p == '\\' || *p == '\'' || *p == '\0')
      return zip_syntax_error(m, "illegal_number");
    u = utf8_decode(&p);
  } else {
    unsigned base = 10;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'o' || p[1] == 'b')) {
      base = p[1] == 'x' ? 16 : p[1] == 'o' ? 8 : 2;
      p += 2;
      if (digit_value(*p) >= (int)base)
        return zip_syntax_error(m, "illegal_number");
    }
    for (; digit_value(*p) < (int)base; p++) {
      unsigned d = (unsigned)digit_value(*p);
      if (u > (UINTPTR_MAX - d) / base)
        fits = false;
      else
        u = u * base + d;
    }
  }
  if (*p != '\0')
    return zip_syntax_error(m, "illegal_number");

  intptr_t n = negative ? -(intptr_t)u : (intptr_t)u;
  *value = MAKE_INTEGER(n);
  if (!fits || u > (uintptr_t)INTPTR_MAX || INTEGER_VALUE(*value) != n)
    return zip_evaluation_error(m, "int_overflow");
  return true;
}

static bool atom_codes(zip_machine_t *m, word_t *arguments) {
  if (m->atoms == NULL) {
    m->error = "no atom table";
    return false;
  }
  word_t a = zip_dereference(arguments[0]);
  if (TAG(a) == TAG_ATOM)
    return unify_codes(m, arguments[1], zip_atom_name(m->atoms, ATOM_INDEX(a)));
  if (TAG(a) != TAG_REFERENCE)
    return zip_type_error(m, "atom", a);

  char text[TEXT_BYTES];
  size_t length;
  switch (list_text(m, arguments[1], text, &length)) {
  case TEXT_PARTIAL:
    return zip_instantiation_error(m);
  case TEXT_ERROR:
    return false;
  case TEXT_OK:
    break;
  }
  uint32_t index;
  if (zip_intern(m, text, length, true, &index) == ATOM_FULL)
    return zip_resource_error(m, "atoms");
  return unify(m, a, MAKE_ATOM(index));
}

static bool number_codes(zip_machine_t *m, word_t *arguments) {
  word_t n = zip_dereference(arguments[0]);
  if (TAG(n) != TAG_REFERENCE && TAG(n) != TAG_INTEGER)
    return zip_type_error(m, "number", n);

  char text[TEXT_BYTES];
  size_t length;
  switch (list_text(m, arguments[1], text, &length)) {
  case TEXT_OK: {
    word_t value = 0;
    return parse_integer(m, text, &value) && unify(m, n, value);
  }
  case TEXT_PARTIAL:
    if (TAG(n) == TAG_REFERENCE)
      return zip_instantiation_error(m);
    format_integer(INTEGER_VALUE(n), text);
    return unify_codes(m, arguments[1], text);
  case TEXT_ERROR:
    break;
  }
  return false;
}

static bool unify_builtin(zip_machine_t *m, word_t *arguments) {
  return unify(m, arguments[0], arguments[1]);
}

static bool choice(zip_machine_t *m, word_t *arguments) {
  word_t *b = m->backtrack_frame;
  return unify(m, arguments[0],
               MAKE_INTEGER(b == NULL ? 0 : b - m->local_stack + 1));
}

static bool cut_barrier(zip_machine_t *m, word_t *arguments) {
  word_t *b = (word_t *)m->current_frame[FRAME_PREVIOUS_CHOICE];
  return unify(m, arguments[0],
               MAKE_INTEGER(b == NULL ? 0 : b - m->local_stack + 1));
}

static bool cut_to(zip_machine_t *m, word_t *arguments) {
  word_t w = zip_dereference(arguments[0]);
  if (TAG(w) != TAG_INTEGER || INTEGER_VALUE(w) < 0 ||
      INTEGER_VALUE(w) > ZIP_LOCAL_STACK_WORDS)
    return zip_type_error(m, "integer", w);
  word_t *target =
      INTEGER_VALUE(w) == 0 ? NULL : m->local_stack + INTEGER_VALUE(w) - 1;
  word_t *b = m->backtrack_frame;
  while (b != NULL && (target == NULL || b > target))
    b = (word_t *)b[FRAME_PREVIOUS_CHOICE];
  if (b != m->backtrack_frame) {
    m->backtrack_frame = b;
    tidy_trail(m);
  }
  return true;
}

static bool throw_builtin(zip_machine_t *m, word_t *arguments) {
  word_t ball = zip_dereference(arguments[0]);
  if (TAG(ball) == TAG_REFERENCE)
    return zip_instantiation_error(m);
  return zip_throw(m, ball);
}

// A catch/3 whose goal left no choice points stops being a choice point.
static bool catch_exit(zip_machine_t *m, word_t *arguments) {
  word_t w = zip_dereference(arguments[0]);
  if (INTEGER_VALUE(w) > 0 &&
      m->backtrack_frame == m->local_stack + INTEGER_VALUE(w) - 1) {
    m->backtrack_frame = (word_t *)m->backtrack_frame[FRAME_PREVIOUS_CHOICE];
    tidy_trail(m);
  }
  return true;
}

// Tells throw/1 entering a catch/3's recovery clause from backtracking into it.
static bool caught(zip_machine_t *m, word_t *arguments) {
  (void)arguments;
  bool c = m->caught;
  m->caught = false;
  return c;
}

static bool callable(zip_machine_t *m, word_t *arguments) {
  word_t w = zip_dereference(arguments[0]);
  if (TAG(w) == TAG_REFERENCE)
    return zip_instantiation_error(m);
  if (TAG(w) == TAG_INTEGER)
    return zip_type_error(m, "callable", w);
  return true;
}

static bool is_compound(word_t w) { return TAG(w) == TAG_COMPOUND; }

static bool var_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return TAG(zip_dereference(arguments[0])) == TAG_REFERENCE;
}

static bool nonvar_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return TAG(zip_dereference(arguments[0])) != TAG_REFERENCE;
}

static bool atom_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return TAG(zip_dereference(arguments[0])) == TAG_ATOM;
}

static bool integer_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return TAG(zip_dereference(arguments[0])) == TAG_INTEGER;
}

static bool atomic_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  word_t w = zip_dereference(arguments[0]);
  return TAG(w) == TAG_ATOM || TAG(w) == TAG_INTEGER;
}

static bool compound_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return is_compound(zip_dereference(arguments[0]));
}

static bool callable_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  word_t w = zip_dereference(arguments[0]);
  return TAG(w) == TAG_ATOM || is_compound(w);
}

// Brent's cycle check, so that a cyclic list fails instead of hanging.
static bool is_list_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  word_t t = zip_dereference(arguments[0]), mark = t;
  for (size_t steps = 0, power = 1;; steps++) {
    if (t == ATOM_NIL)
      return true;
    if (!is_compound(t) || IS_STRUCTURE(t))
      return false;
    t = zip_dereference(POINTER(t)[1]);
    if (t == mark)
      return false;
    if (steps == power) {
      mark = t;
      power *= 2;
      steps = 0;
    }
  }
}

static size_t arity_of(word_t w) {
  return IS_STRUCTURE(w) ? FUNCTOR_ARITY(POINTER(w)[0]) : 2;
}

static word_t *arguments_of(word_t w) {
  return IS_STRUCTURE(w) ? POINTER(w) + 1 : POINTER(w);
}

// TODO: very naive
static bool ground(word_t t) {
  for (;;) {
    t = zip_dereference(t);
    if (TAG(t) == TAG_REFERENCE)
      return false;
    if (!is_compound(t))
      return true;
    size_t n = arity_of(t);
    word_t *a = arguments_of(t);
    for (size_t i = 0; i + 1 < n; i++)
      if (!ground(a[i]))
        return false;
    t = a[n - 1];
  }
}

static bool ground_builtin(zip_machine_t *m, word_t *arguments) {
  (void)m;
  return ground(arguments[0]);
}

static int rank(word_t w) {
  switch (TAG(w)) {
  case TAG_REFERENCE:
    return 0;
  case TAG_INTEGER:
    return 1;
  case TAG_ATOM:
    return 2;
  default:
    return 3;
  }
}

static int sign(intptr_t d) { return (d > 0) - (d < 0); }

static const char *name_of(const zip_machine_t *m, word_t w) {
  if (TAG(w) == TAG_ATOM)
    return zip_atom_name(m->atoms, ATOM_INDEX(w));
  return IS_STRUCTURE(w) ? zip_atom_name(m->atoms, FUNCTOR_ATOM(POINTER(w)[0]))
                         : ".";
}

static int compare_terms(const zip_machine_t *m, word_t a, word_t b) {
  for (;;) {
    a = zip_dereference(a);
    b = zip_dereference(b);
    if (a == b)
      return 0;
    int d = rank(a) - rank(b);
    if (d != 0)
      return sign(d);
    switch (TAG(a)) {
    case TAG_REFERENCE:
      return POINTER(a) < POINTER(b) ? -1 : 1;
    case TAG_INTEGER:
      return INTEGER_VALUE(a) < INTEGER_VALUE(b) ? -1 : 1;
    case TAG_ATOM:
      return sign(strcmp(name_of(m, a), name_of(m, b)));
    }
    size_t n = arity_of(a), nb = arity_of(b);
    if (n != nb)
      return n < nb ? -1 : 1;
    if ((d = strcmp(name_of(m, a), name_of(m, b))) != 0)
      return sign(d);
    word_t *x = arguments_of(a), *y = arguments_of(b);
    for (size_t i = 0; i + 1 < n; i++)
      if ((d = compare_terms(m, x[i], y[i])) != 0)
        return d;
    a = x[n - 1];
    b = y[n - 1];
  }
}

static bool equal(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) == 0;
}

static bool not_equal(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) != 0;
}

static bool before(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) < 0;
}

static bool after(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) > 0;
}

static bool not_after(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) <= 0;
}

static bool not_before(zip_machine_t *m, word_t *arguments) {
  return compare_terms(m, arguments[0], arguments[1]) >= 0;
}

static bool compare_builtin(zip_machine_t *m, word_t *arguments) {
  word_t order = zip_dereference(arguments[0]);
  if (TAG(order) != TAG_REFERENCE) {
    if (TAG(order) != TAG_ATOM)
      return zip_type_error(m, "atom", order);
    const char *name = zip_atom_name(m->atoms, ATOM_INDEX(order));
    if (strcmp(name, "<") != 0 && strcmp(name, "=") != 0 &&
        strcmp(name, ">") != 0)
      return zip_domain_error(m, "order", order);
  }
  int d = compare_terms(m, arguments[1], arguments[2]);
  uint32_t index;
  if (zip_intern(m,
                 d < 0   ? "<"
                 : d > 0 ? ">"
                         : "=",
                 1, false, &index) == ATOM_FULL)
    return m->error == NULL && m->overflow == ZIP_OVERFLOW_NONE &&
           zip_resource_error(m, "atoms");
  return unify(m, order, MAKE_ATOM(index));
}

const zip_procedure_t zip_builtins[] = {
    {"atom_codes", 2, NULL, atom_codes},
    {"number_codes", 2, NULL, number_codes},
    {"$call", 1, NULL, zip_call},
    {"call", 1, NULL, zip_call},
    {"=", 2, NULL, unify_builtin},
    {"$choice", 1, NULL, choice},
    {"$cut_to", 1, NULL, cut_to},
    {"$cut_barrier", 1, NULL, cut_barrier},
    {"$callable", 1, NULL, callable},
    {"throw", 1, NULL, throw_builtin},
    {"$catch_exit", 1, NULL, catch_exit},
    {"$caught", 0, NULL, caught},
    {"var", 1, NULL, var_builtin},
    {"nonvar", 1, NULL, nonvar_builtin},
    {"atom", 1, NULL, atom_builtin},
    {"integer", 1, NULL, integer_builtin},
    {"number", 1, NULL, integer_builtin},
    {"atomic", 1, NULL, atomic_builtin},
    {"compound", 1, NULL, compound_builtin},
    {"callable", 1, NULL, callable_builtin},
    {"is_list", 1, NULL, is_list_builtin},
    {"ground", 1, NULL, ground_builtin},
    {"==", 2, NULL, equal},
    {"\\==", 2, NULL, not_equal},
    {"@<", 2, NULL, before},
    {"@>", 2, NULL, after},
    {"@=<", 2, NULL, not_after},
    {"@>=", 2, NULL, not_before},
    {"compare", 3, NULL, compare_builtin},
};

const size_t zip_builtin_count = sizeof zip_builtins / sizeof zip_builtins[0];
