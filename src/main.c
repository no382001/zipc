#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "image.h"

#define IMAGE_BYTES 65536

static uint8_t image_bytes[IMAGE_BYTES];
static zip_image_t image;
static zip_machine_t machine;

static bool is_lower(char c) { return c >= 'a' && c <= 'z'; }

static bool is_alnum(char c) {
  return is_lower(c) || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
         c == '_';
}

static bool is_symbol(char c) {
  return strchr("+-*/\\^<>=~:.?@#&$", c) != NULL;
}

// Whether writeq/1 writes the atom Name without quotes.
static bool plain_atom(const char *name) {
  if (strcmp(name, "[]") == 0 || strcmp(name, "!") == 0 ||
      strcmp(name, ";") == 0 || strcmp(name, "{}") == 0)
    return true;
  if (is_lower(name[0])) {
    for (const char *p = name + 1; *p != '\0'; p++)
      if (!is_alnum(*p))
        return false;
    return true;
  }
  if (name[0] == '\0' || strcmp(name, ".") == 0)
    return false;
  for (const char *p = name; *p != '\0'; p++)
    if (!is_symbol(*p))
      return false;
  return true;
}

static void print_atom(const char *name) {
  if (plain_atom(name)) {
    fputs(name, stdout);
    return;
  }
  putchar('\'');
  for (const char *p = name; *p != '\0'; p++) {
    switch (*p) {
    case '\'':
      fputs("\\'", stdout);
      break;
    case '\\':
      fputs("\\\\", stdout);
      break;
    case '\n':
      fputs("\\n", stdout);
      break;
    case '\t':
      fputs("\\t", stdout);
      break;
    default:
      putchar(*p);
    }
  }
  putchar('\'');
}

static void print_term(const zip_machine_t *m, word_t t) {
  t = zip_dereference(t);
  switch (TAG(t)) {
  case TAG_REFERENCE:
    if (POINTER(t) >= m->local_stack &&
        POINTER(t) < m->local_stack + ZIP_LOCAL_STACK_WORDS)
      printf("_L%td", POINTER(t) - m->local_stack);
    else
      printf("_G%td", POINTER(t) - m->global_stack);
    break;
  case TAG_INTEGER:
    printf("%" PRIdPTR, INTEGER_VALUE(t));
    break;
  case TAG_ATOM:
    print_atom(zip_atom_name(&image.atoms, ATOM_INDEX(t)));
    break;
  case TAG_COMPOUND:
    if (IS_STRUCTURE(t)) {
      word_t *p = POINTER(t);
      const char *name = zip_atom_name(&image.atoms, FUNCTOR_ATOM(p[0]));
      if (FUNCTOR_ARITY(p[0]) == 2 && strcmp(name, "/") == 0) {
        print_term(m, p[1]);
        putchar('/');
        print_term(m, p[2]);
        break;
      }
      print_atom(name);
      putchar('(');
      for (word_t i = 1; i <= FUNCTOR_ARITY(p[0]); i++) {
        if (i > 1)
          putchar(',');
        print_term(m, p[i]);
      }
      putchar(')');
      break;
    }
    putchar('[');
    for (;;) {
      print_term(m, POINTER(t)[0]);
      t = zip_dereference(POINTER(t)[1]);
      if (TAG(t) != TAG_COMPOUND || IS_STRUCTURE(t))
        break;
      putchar(',');
    }
    if (t != ATOM_NIL) {
      putchar('|');
      print_term(m, t);
    }
    putchar(']');
    break;
  }
}

static uint32_t error_atom(void) {
  uint32_t index;
  zip_atom_intern(&image.atoms, "error", 5, false, &index);
  return index;
}

static void print_answer(const zip_machine_t *m, const zip_query_t *q) {
  if (q->variable_count == 0) {
    printf("true");
    return;
  }
  for (uint8_t i = 0; i < q->variable_count; i++) {
    printf("%s%s = ", i > 0 ? ", " : "", q->variables[i]);
    print_term(m, zip_query_variable(m, FRAME_ARGUMENTS + i));
  }
}

// Prints all answers
static bool run_query(const zip_query_t *q) {
  zip_machine_t *m = &machine;

  printf("?- %s\n", q->text);
  m->atoms = &image.atoms;
  m->procedures = &image.procedure_table;
  zip_initialize(m, &q->clause);
  zip_status_t status = zip_run(m);
  const char *lead = "   ";

  for (;;) {
    switch (status) {
    case ZIP_HALT:
      printf("%s", lead);
      print_answer(m, q);
      if (m->backtrack_frame == NULL) {
        printf(".\n");
        return true;
      }
      printf("\n");
      lead = ";  ";
      status = zip_redo(m);
      break;
    case ZIP_FAIL:
      printf("%sfalse.\n", lead);
      return true;
    case ZIP_THROW: {
      // As Scryer Prolog prints it.
      word_t ball = zip_dereference(m->ball);
      bool error = TAG(ball) == TAG_COMPOUND && IS_STRUCTURE(ball) &&
                   POINTER(ball)[0] == MAKE_FUNCTOR(error_atom(), 2);
      printf("%s%s", lead, error ? "" : "throw(");
      print_term(m, ball);
      printf("%s.\n", error ? "" : ")");
      return false;
    }
    case ZIP_ERROR:
      printf("%serror: %s\n", lead, m->error);
      return false;
    }
  }
}

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: %s IMAGE\n", argv[0]);
    return 2;
  }
  FILE *f = fopen(argv[1], "rb");
  if (f == NULL) {
    perror(argv[1]);
    return 1;
  }
  size_t length = fread(image_bytes, 1, sizeof image_bytes, f);
  bool too_large = length == sizeof image_bytes && fgetc(f) != EOF;
  bool read_error = ferror(f) != 0;
  fclose(f);
  if (read_error || too_large) {
    fprintf(stderr, "%s: %s\n", argv[1],
            read_error ? "read error" : "image too large");
    return 1;
  }
  if (!zip_load(&image, image_bytes, length)) {
    fprintf(stderr, "%s: byte %zu: %s\n", argv[1], image.error_offset,
            image.error);
    return 1;
  }

  bool ok = true;
  for (uint16_t i = 0; i < image.query_count; i++)
    if (!run_query(&image.queries[i]))
      ok = false;
  return ok ? 0 : 1;
}
