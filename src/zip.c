#include <string.h>

#include "unify.h"
#include "zip.h"

#define DISPATCH(mode, opcode) (((uint32_t)(mode) << 6) | (uint32_t)(opcode))
#define ANY_MODE(opcode)                                                       \
  case DISPATCH(MODE_MATCH, opcode):                                           \
  case DISPATCH(MODE_COPY, opcode):                                            \
  case DISPATCH(MODE_ARGUMENT, opcode)

#define MAX_ARITY 255

const zip_opcode_info_t zip_opcodes[] = {
    {OPCODE_VOID, "void", 0, {0}},
    {OPCODE_VAR, "var", 1, {OPERAND_LOCAL}},
    {OPCODE_FIRSTVAR, "firstvar", 1, {OPERAND_LOCAL}},
    {OPCODE_POP, "pop", 0, {0}},
    {OPCODE_SKIPVAR, "skipvar", 0, {0}},
    {OPCODE_FUNCTOR, "functor", 2, {OPERAND_FUNCTOR, OPERAND_BYTE}},
    {OPCODE_LASTFUNCTOR, "lastfunctor", 2, {OPERAND_FUNCTOR, OPERAND_BYTE}},
    {OPCODE_CONSTANT, "constant", 1, {OPERAND_CONSTANT}},
    {OPCODE_ENTER, "enter", 1, {OPERAND_BYTE}},
    {OPCODE_RETURN, "return", 1, {OPERAND_BYTE}},
    {OPCODE_ARGMODE, "argmode", 1, {OPERAND_BYTE}},
    {OPCODE_DEPART, "depart", 2, {OPERAND_PROCEDURE, OPERAND_BYTE}},
    {OPCODE_CALL, "call", 1, {OPERAND_PROCEDURE}},
    {OPCODE_PROCEED, "proceed", 2, {OPERAND_PROCEDURE, OPERAND_BYTE}},
    {OPCODE_FAIL, "fail", 0, {0}},
    {OPCODE_CUT, "cut", 0, {0}},
    {OPCODE_IMMED, "immed", 1, {OPERAND_BYTE}},
    {OPCODE_GLOFIRVAR, "glofirvar", 1, {OPERAND_LOCAL}},
    {OPCODE_GLOVAR, "glovar", 1, {OPERAND_LOCAL}},
    {OPCODE_CONSLIST, "conslist", 0, {0}},
    {OPCODE_LASTCONSLIST, "lastconslist", 0, {0}},
    {OPCODE_CONSTNIL, "constnil", 0, {0}},
    {OPCODE_PUSHVAR, "pushvar", 1, {OPERAND_LOCAL}},
    {OPCODE_PUSHIMMED, "pushimmed", 1, {OPERAND_BYTE}},
    {OPCODE_PUSHCONST, "pushconst", 1, {OPERAND_CONSTANT}},
    {OPCODE_ADD, "add", 0, {0}},
    {OPCODE_SUB, "sub", 0, {0}},
    {OPCODE_ISVAR, "isvar", 1, {OPERAND_LOCAL}},
    {OPCODE_ISFIRST, "isfirst", 1, {OPERAND_LOCAL}},
    {OPCODE_ISVOID, "isvoid", 0, {0}},
    {OPCODE_LT, "lt", 0, {0}},
    {OPCODE_LE, "le", 0, {0}},
    {OPCODE_GT, "gt", 0, {0}},
    {OPCODE_GE, "ge", 0, {0}},
    {OPCODE_EQ, "eq", 0, {0}},
    {OPCODE_NE, "ne", 0, {0}},
    {OPCODE_HALT, "halt", 0, {0}},
};

const size_t zip_opcode_count = sizeof zip_opcodes / sizeof zip_opcodes[0];

word_t zip_dereference(word_t w) {
  while (TAG(w) == TAG_REFERENCE) {
    word_t v = *POINTER(w);
    if (v == w)
      break;
    w = v;
  }
  return w;
}

// Moves the unbound frame variable *w to a new global cell, and makes *w a
// reference to it.
static bool globalize(zip_machine_t *m, word_t *w) {
  word_t *p = new_global(m, 1);
  if (p == NULL)
    return false;
  *p = MAKE_REFERENCE(p);
  if (!bind(m, POINTER(*w), MAKE_REFERENCE(p)))
    return false;
  *w = MAKE_REFERENCE(p);
  return true;
}

_Static_assert((ZIP_PROCEDURE_SLOTS & (ZIP_PROCEDURE_SLOTS - 1)) == 0,
               "ZIP_PROCEDURE_SLOTS must be a power of two");

static uint32_t procedure_slot(word_t functor) {
  return ((uint32_t)(functor >> 3) * 2654435761u >> 16) &
         (ZIP_PROCEDURE_SLOTS - 1);
}

bool zip_procedure_add(zip_procedure_table_t *table, word_t functor,
                       const zip_procedure_t *procedure) {
  uint32_t s = procedure_slot(functor);
  for (uint32_t n = 0; n < ZIP_PROCEDURE_SLOTS; n++) {
    if (table->functors[s] == 0 || table->functors[s] == functor) {
      table->functors[s] = functor;
      table->procedures[s] = procedure;
      return true;
    }
    s = (s + 1) & (ZIP_PROCEDURE_SLOTS - 1);
  }
  return false;
}

// TODO: a procedure pointer on each atom, chained by arity, instead of a hash
const zip_procedure_t *zip_procedure_find(const zip_procedure_table_t *table,
                                          word_t functor) {
  uint32_t s = procedure_slot(functor);
  for (uint32_t n = 0; n < ZIP_PROCEDURE_SLOTS && table->functors[s] != 0;
       n++) {
    if (table->functors[s] == functor)
      return table->procedures[s];
    s = (s + 1) & (ZIP_PROCEDURE_SLOTS - 1);
  }
  return NULL;
}

const zip_procedure_t zip_control = {"control construct", 0, NULL, NULL};

bool zip_call(zip_machine_t *m, word_t *arguments) {
  (void)arguments;
  m->error = "call/1 run outside zip_run";
  return false;
}

static const zip_procedure_t *resolve_call(zip_machine_t *m,
                                           word_t *arguments) {
  const zip_procedure_t *procedure;
  do {
    word_t goal = zip_dereference(arguments[0]);
    word_t functor;
    if (TAG(goal) == TAG_ATOM) {
      functor = MAKE_FUNCTOR(ATOM_INDEX(goal), 0);
    } else if (TAG(goal) == TAG_COMPOUND && IS_STRUCTURE(goal)) {
      functor = POINTER(goal)[0];
    } else if (TAG(goal) == TAG_REFERENCE) {
      zip_instantiation_error(m);
      return NULL;
    } else if (TAG(goal) == TAG_INTEGER) {
      zip_type_error(m, "callable", goal);
      return NULL;
    } else {
      functor = 0;
    }
    procedure =
        functor != 0 ? zip_procedure_find(m->procedures, functor) : NULL;
    if (procedure == &zip_control) {
      procedure = m->procedures->control;
      arguments[0] = goal;
      break;
    }
    if (procedure == NULL) {
      zip_existence_error(m, goal);
      return NULL;
    }
    for (uint8_t i = 0; i < procedure->arity; i++)
      arguments[i] = POINTER(goal)[i + 1];
  } while (procedure->builtin == zip_call);
  return procedure;
}

static bool push_context(zip_machine_t *m) {
  if (m->scratchpad_top == m->scratchpad + ZIP_SCRATCHPAD_DEPTH) {
    m->error = "scratchpad stack overflow";
    return false;
  }
  m->scratchpad_top->mode = m->mode;
  m->scratchpad_top->data = m->data + 1;
  m->scratchpad_top++;
  return true;
}

static bool key_matches(word_t key, word_t argument) {
  if (key == KEY_ANY || TAG(argument) == TAG_REFERENCE)
    return true;
  if (TAG(argument) == TAG_COMPOUND)
    return key == (IS_STRUCTURE(argument) ? POINTER(argument)[0] : KEY_CONS);
  return key == argument;
}

static const zip_clause_t *next_match(const zip_clause_t *c, word_t argument) {
  for (; c != NULL; c = c->next)
    if (key_matches(c->key, argument))
      return c;
  return NULL;
}

// Start the first clause from c on that matches the goal in frame f. Looks
// ahead for a second candidate (Clocksin 1984, section 7): only if there is
// one does f become a choice point.
static bool enter_procedure(zip_machine_t *m, word_t *f,
                            const zip_clause_t *c) {
  const zip_procedure_t *procedure = c->procedure;
  // A word tagged REFERENCE matches every key, which is right for arity 0.
  word_t argument = procedure->arity > 0 ? zip_dereference(f[FRAME_ARGUMENTS])
                                         : (word_t)TAG_REFERENCE;

  c = next_match(c, argument);
  if (c == NULL)
    return false;

  // This is also the choice point a cut in this frame goes back to.
  f[FRAME_PREVIOUS_CHOICE] = (word_t)m->backtrack_frame;
  const zip_clause_t *alternative = next_match(c->next, argument);
  if (alternative != NULL) {
    f[FRAME_ALTERNATIVE] = (word_t)alternative;
    f[FRAME_GLOBAL_MARK] = (word_t)m->global_top;
    f[FRAME_TRAIL_MARK] = (word_t)m->trail_top;
    m->backtrack_frame = f;
  }

  f[FRAME_SIZE] = FRAME_ARGUMENTS + procedure->arity;
  f[FRAME_CLAUSE] = (word_t)c;
  m->current_frame = f;
  m->clause = c;
  m->program_counter = c->code;
  m->mode = MODE_MATCH;
  m->data = f + FRAME_ARGUMENTS;
  m->scratchpad_top = m->scratchpad;
  return true;
}

static void undo_trail(zip_machine_t *m, word_t **mark) {
  while (m->trail_top > mark) {
    word_t *variable = *--m->trail_top;
    if (variable == &m->atom_mark)
      zip_atom_pop(m->atoms);
    else
      *variable = MAKE_REFERENCE(variable);
  }
}

zip_atom_result_t zip_intern(zip_machine_t *m, const char *name, size_t length,
                             bool copy, uint32_t *index) {
  zip_atom_result_t r = zip_atom_intern(m->atoms, name, length, copy, index);
  if (r != ATOM_ADDED || m->backtrack_frame == NULL)
    return r;
  if (m->trail_top == m->trail + ZIP_TRAIL_WORDS - ZIP_TRAIL_RESERVE) {
    zip_atom_pop(m->atoms);
    m->overflow = ZIP_OVERFLOW_TRAIL;
    return ATOM_FULL;
  }
  *m->trail_top++ = &m->atom_mark;
  return r;
}

// Atoms made since the catch are part of the ball, so they must outlive it.
static void keep_atoms(zip_machine_t *m, const word_t *block, size_t size) {
  uint32_t newest = 0;
  bool any = false;
  for (const word_t *p = block; p < block + size; p++) {
    if (TAG(*p) != TAG_ATOM)
      continue;
    uint32_t i = IS_FUNCTOR(*p) ? FUNCTOR_ATOM(*p) : ATOM_INDEX(*p);
    if (!any || i > newest)
      newest = i;
    any = true;
  }
  if (!any || newest < m->atoms->count)
    return;
  uint32_t first = m->atoms->count;
  zip_atom_restore(m->atoms, newest);
  for (uint32_t i = first; i <= newest && m->backtrack_frame != NULL; i++) {
    if (m->trail_top == m->trail + ZIP_TRAIL_WORDS - ZIP_TRAIL_RESERVE) {
      m->error = "trail overflow";
      return;
    }
    *m->trail_top++ = &m->atom_mark;
  }
}

static bool backtrack(zip_machine_t *m) {
  while (m->backtrack_frame != NULL) {
    word_t *f = m->backtrack_frame;

    undo_trail(m, (word_t **)f[FRAME_TRAIL_MARK]);
    m->global_top = (word_t *)f[FRAME_GLOBAL_MARK];
    m->backtrack_frame = (word_t *)f[FRAME_PREVIOUS_CHOICE];
    if (enter_procedure(m, f, (const zip_clause_t *)f[FRAME_ALTERNATIVE]))
      return true;
  }
  return false;
}

// Lowest local stack address not used by the current frame or a choice point.
static word_t *frame_top(const zip_machine_t *m) {
  word_t *top = m->current_frame + m->current_frame[FRAME_SIZE];
  if (m->backtrack_frame != NULL) {
    word_t *b = m->backtrack_frame + m->backtrack_frame[FRAME_SIZE];
    if (b > top)
      top = b;
  }
  return top;
}

void zip_initialize(zip_machine_t *m, const zip_clause_t *query) {
  word_t *f = m->local_stack;

  f[FRAME_SIZE] = FRAME_ARGUMENTS;
  f[FRAME_CONTINUATION] = 0;
  f[FRAME_CONTINUATION_FRAME] = 0;
  f[FRAME_PREVIOUS_CHOICE] = 0;
  f[FRAME_CLAUSE] = (word_t)query;

  m->program_counter = query->code;
  m->mode = MODE_ARGUMENT;
  m->clause = query;
  m->current_frame = f;
  m->callee_frame = f + FRAME_ARGUMENTS;
  m->data = m->callee_frame + FRAME_ARGUMENTS;
  m->global_top = m->global_stack;
  m->backtrack_frame = NULL;
  m->trail_top = m->trail;
  m->scratchpad_top = m->scratchpad;
  m->error = NULL;
  m->ball = 0;
  m->caught = false;
  m->builtin = NULL;
  m->overflow = ZIP_OVERFLOW_NONE;
  m->reserve_open = false;
  if (m->atoms != NULL)
    zip_intern_error_atoms(m);
}

word_t zip_query_variable(const zip_machine_t *m, uint8_t slot) {
  return m->local_stack[slot];
}

static bool in_block(const word_t *p, const word_t *block, const word_t *end) {
  return p >= block && p < end;
}

// Binding each variable to its copy until done keeps shared variables shared.
static bool copy_ball(zip_machine_t *m, word_t ball, word_t **block) {
  word_t *start = m->global_top;
  word_t **bound = m->trail_top;
  word_t **trail_end = m->trail + ZIP_TRAIL_WORDS;
  *block = start;
  if (new_global(m, 1) == NULL)
    return false;
  *start = ball;
  bool ok = true;
  for (word_t *scan = start; ok && scan < m->global_top; scan++) {
    word_t w = zip_dereference(*scan);
    if (TAG(w) == TAG_REFERENCE &&
        !in_block(POINTER(w), start, m->global_top)) {
      if (bound == trail_end)
        m->overflow = ZIP_OVERFLOW_TRAIL;
      word_t *v = bound == trail_end ? NULL : new_global(m, 1);
      if (v == NULL) {
        ok = false;
        break;
      }
      *v = MAKE_REFERENCE(v);
      *POINTER(w) = MAKE_REFERENCE(v);
      *bound++ = POINTER(w);
      w = MAKE_REFERENCE(v);
    } else if (TAG(w) == TAG_COMPOUND &&
               !in_block(POINTER(w), start, m->global_top)) {
      word_t *p = POINTER(w);
      size_t size = IS_FUNCTOR(p[0]) ? FUNCTOR_ARITY(p[0]) + 1 : 2;
      word_t *q = new_global(m, size);
      if (q == NULL) {
        ok = false;
        break;
      }
      memcpy(q, p, size * sizeof *p);
      w = MAKE_COMPOUND(q);
    }
    *scan = w;
  }
  for (word_t **v = m->trail_top; v < bound; v++)
    **v = MAKE_REFERENCE(*v);
  if (!ok)
    m->global_top = start;
  return ok;
}

static void slide_ball(zip_machine_t *m, word_t **block, word_t *to) {
  word_t *from = *block;
  size_t size = (size_t)(m->global_top - from);
  if (to != from) {
    memmove(to, from, size * sizeof *from);
    uintptr_t shift = (uintptr_t)(from - to) * sizeof *from;
    for (word_t *p = to; p < to + size; p++)
      if (TAG(*p) == TAG_REFERENCE || TAG(*p) == TAG_COMPOUND)
        *p -= shift;
  }
  m->global_top = to + size;
  *block = to;
}

static bool is_catch(const word_t *f) {
  const zip_procedure_t *p = ((const zip_clause_t *)f[FRAME_CLAUSE])->procedure;
  return p->arity == 3 && p->builtin == NULL && strcmp(p->name, "catch") == 0;
}

// A catch/3 whose goal has exited is no longer in the continuation chain.
static bool is_running(const zip_machine_t *m, const word_t *f) {
  for (const word_t *c = m->current_frame; c != NULL;
       c = (const word_t *)c[FRAME_CONTINUATION_FRAME])
    if (c == f)
      return true;
  return false;
}

static bool throw_overflow(zip_machine_t *m) {
  static const char *const names[] = {"", "global_stack", "local_stack",
                                      "trail"};
  const char *what = names[m->overflow];
  m->overflow = ZIP_OVERFLOW_NONE;
  m->reserve_open = true;
  m->builtin = NULL;
  zip_resource_error(m, what);
  if (m->overflow != ZIP_OVERFLOW_NONE && m->error == NULL)
    m->error = "no room to throw a resource error";
  return m->error == NULL;
}

static bool unwind_to_catch(zip_machine_t *m) {
  word_t ball = zip_dereference(m->ball);
  m->ball = 0;
  // An atomic ball needs no copy, and so no room on the global stack.
  bool atomic = TAG(ball) == TAG_ATOM || TAG(ball) == TAG_INTEGER;
  word_t *block = &ball;
  if (!atomic && !copy_ball(m, ball, &block)) {
    if (!throw_overflow(m))
      return false;
    if (!copy_ball(m, zip_dereference(m->ball), &block)) {
      m->error = "no room to throw a resource error";
      return false;
    }
    m->ball = 0;
  }

  for (word_t *f = m->backtrack_frame; f != NULL;
       f = (word_t *)f[FRAME_PREVIOUS_CHOICE]) {
    undo_trail(m, (word_t **)f[FRAME_TRAIL_MARK]);
    if (!is_catch(f) || !is_running(m, f))
      continue;
    word_t *mark = (word_t *)f[FRAME_GLOBAL_MARK];
    if (atomic)
      m->global_top = mark;
    else
      slide_ball(m, &block, mark);
    // Counting the ball as older than f undoes a failed unify in it too.
    m->backtrack_frame = f;
    keep_atoms(m, block, atomic ? 1 : (size_t)(m->global_top - block));
    f[FRAME_GLOBAL_MARK] = (word_t)m->global_top;
    bool unified = unify(m, f[FRAME_ARGUMENTS + 1], block[0]);
    f[FRAME_GLOBAL_MARK] = (word_t)mark;
    if (m->error != NULL)
      return false;
    if (unified) {
      m->backtrack_frame = (word_t *)f[FRAME_PREVIOUS_CHOICE];
      m->caught = true;
      return enter_procedure(m, f, (const zip_clause_t *)f[FRAME_ALTERNATIVE]);
    }
    undo_trail(m, (word_t **)f[FRAME_TRAIL_MARK]);
  }
  m->backtrack_frame = NULL;
  keep_atoms(m, block, atomic ? 1 : (size_t)(m->global_top - block));
  m->ball = block[0];
  return false;
}

// False leaves the uncaught ball in m->ball, unless m->error is set.
static bool unwind(zip_machine_t *m) {
  m->reserve_open = true;
  bool caught = unwind_to_catch(m);
  m->reserve_open = false;
  if (m->overflow != ZIP_OVERFLOW_NONE && m->error == NULL)
    m->error = "stack overflow while unwinding";
  return caught && m->error == NULL;
}

// Tags r as an integer word; false, with an error thrown, if it does not fit.
static bool make_integer(zip_machine_t *m, intptr_t r, word_t *w) {
  *w = MAKE_INTEGER(r);
  if (INTEGER_VALUE(*w) != r) {
    m->builtin = NULL;
    return zip_evaluation_error(m, "int_overflow");
  }
  return true;
}

zip_status_t zip_run(zip_machine_t *m) {
  intptr_t stack[ZIP_ARITHMETIC_DEPTH];
  int sp = 0;
  for (;;) {
    uint8_t opcode = *m->program_counter++;
    word_t c;
    bool push;

    switch (DISPATCH(m->mode, opcode)) {
    case DISPATCH(MODE_MATCH, OPCODE_CONSTNIL):
      c = ATOM_NIL;
      goto match_constant;
    case DISPATCH(MODE_MATCH, OPCODE_IMMED):
      c = MAKE_INTEGER(*m->program_counter++);
      goto match_constant;
    case DISPATCH(MODE_MATCH, OPCODE_CONSTANT):
      c = m->clause->external_references[*m->program_counter++].value;
    match_constant: {
      word_t t = zip_dereference(*m->data++);
      if (TAG(t) == TAG_REFERENCE) {
        if (!bind(m, POINTER(t), c))
          goto fail;
      } else if (t != c) {
        goto fail;
      }
      break;
    }
    case DISPATCH(MODE_COPY, OPCODE_CONSTNIL):
    case DISPATCH(MODE_ARGUMENT, OPCODE_CONSTNIL):
      *m->data++ = ATOM_NIL;
      break;
    case DISPATCH(MODE_COPY, OPCODE_IMMED):
    case DISPATCH(MODE_ARGUMENT, OPCODE_IMMED):
      *m->data++ = MAKE_INTEGER(*m->program_counter++);
      break;
    case DISPATCH(MODE_COPY, OPCODE_CONSTANT):
    case DISPATCH(MODE_ARGUMENT, OPCODE_CONSTANT):
      *m->data++ = m->clause->external_references[*m->program_counter++].value;
      break;

      ANY_MODE(OPCODE_SKIPVAR) : m->data++;
      break;

    case DISPATCH(MODE_MATCH, OPCODE_VOID):
      m->data++;
      break;
    case DISPATCH(MODE_COPY, OPCODE_VOID): {
      word_t *p = m->data++;
      *p = MAKE_REFERENCE(p);
      break;
    }
    case DISPATCH(MODE_ARGUMENT, OPCODE_VOID): {
      word_t *p = new_global(m, 1);
      if (p == NULL)
        goto fail;
      *p = MAKE_REFERENCE(p);
      *m->data++ = MAKE_REFERENCE(p);
      break;
    }

    case DISPATCH(MODE_MATCH, OPCODE_FIRSTVAR):
    case DISPATCH(MODE_MATCH, OPCODE_GLOFIRVAR):
      m->current_frame[*m->program_counter++] = *m->data++;
      break;
    case DISPATCH(MODE_COPY, OPCODE_FIRSTVAR):
    case DISPATCH(MODE_COPY, OPCODE_GLOFIRVAR): {
      word_t *p = m->data++;
      *p = MAKE_REFERENCE(p);
      m->current_frame[*m->program_counter++] = MAKE_REFERENCE(p);
      break;
    }
    // A variable first met in a goal lives in its slot in this frame.
    case DISPATCH(MODE_ARGUMENT, OPCODE_FIRSTVAR): {
      word_t *p = &m->current_frame[*m->program_counter++];
      *p = MAKE_REFERENCE(p);
      *m->data++ = MAKE_REFERENCE(p);
      break;
    }
    // The last goal may take over this frame, so its variables go global.
    case DISPATCH(MODE_ARGUMENT, OPCODE_GLOFIRVAR): {
      word_t *p = new_global(m, 1);
      if (p == NULL)
        goto fail;
      *p = MAKE_REFERENCE(p);
      m->current_frame[*m->program_counter++] = *m->data++ = MAKE_REFERENCE(p);
      break;
    }

    case DISPATCH(MODE_MATCH, OPCODE_VAR):
    case DISPATCH(MODE_MATCH, OPCODE_GLOVAR):
      if (!unify(m, m->current_frame[*m->program_counter++], *m->data++))
        goto fail;
      break;
    case DISPATCH(MODE_ARGUMENT, OPCODE_VAR):
      *m->data++ = m->current_frame[*m->program_counter++];
      break;
    // A structure is global, so it must not point to a frame variable.
    case DISPATCH(MODE_COPY, OPCODE_VAR):
    case DISPATCH(MODE_COPY, OPCODE_GLOVAR):
      c = zip_dereference(m->current_frame[*m->program_counter++]);
      if (TAG(c) == TAG_REFERENCE && is_local(m, POINTER(c)) &&
          !globalize(m, &c))
        goto fail;
      *m->data++ = c;
      break;
    // Only a variable of this frame is unsafe: older frames outlive the call.
    case DISPATCH(MODE_ARGUMENT, OPCODE_GLOVAR):
      c = zip_dereference(m->current_frame[*m->program_counter++]);
      if (TAG(c) == TAG_REFERENCE && POINTER(c) >= m->current_frame &&
          is_local(m, POINTER(c)) && !globalize(m, &c))
        goto fail;
      *m->data++ = c;
      break;

    case DISPATCH(MODE_MATCH, OPCODE_CONSLIST):
      push = true;
      goto match_cons;
    case DISPATCH(MODE_MATCH, OPCODE_LASTCONSLIST):
      push = false;
    match_cons: {
      word_t t = zip_dereference(*m->data);
      if (TAG(t) == TAG_COMPOUND && !IS_STRUCTURE(t)) {
        if (push && !push_context(m))
          goto fail;
        m->data = POINTER(t);
      } else if (TAG(t) == TAG_REFERENCE) {
        word_t *p = new_global(m, 2);
        if (p == NULL || !bind(m, POINTER(t), MAKE_COMPOUND(p)))
          goto fail;
        if (push && !push_context(m))
          goto fail;
        m->data = p;
        m->mode = MODE_COPY;
      } else {
        goto fail;
      }
      break;
    }

    case DISPATCH(MODE_MATCH, OPCODE_FUNCTOR):
      push = true;
      goto match_structure;
    case DISPATCH(MODE_MATCH, OPCODE_LASTFUNCTOR):
      push = false;
    match_structure: {
      c = m->clause->external_references[*m->program_counter++].value;
      uint8_t arity = *m->program_counter++;
      word_t t = zip_dereference(*m->data);
      if (TAG(t) == TAG_COMPOUND && POINTER(t)[0] == c) {
        if (push && !push_context(m))
          goto fail;
        m->data = POINTER(t) + 1;
      } else if (TAG(t) == TAG_REFERENCE) {
        word_t *p = new_global(m, (size_t)arity + 1);
        if (p == NULL || !bind(m, POINTER(t), MAKE_COMPOUND(p)))
          goto fail;
        if (push && !push_context(m))
          goto fail;
        p[0] = c;
        m->data = p + 1;
        m->mode = MODE_COPY;
      } else {
        goto fail;
      }
      break;
    }
    case DISPATCH(MODE_COPY, OPCODE_FUNCTOR):
    case DISPATCH(MODE_ARGUMENT, OPCODE_FUNCTOR):
      push = true;
      goto build_structure;
    case DISPATCH(MODE_COPY, OPCODE_LASTFUNCTOR):
    case DISPATCH(MODE_ARGUMENT, OPCODE_LASTFUNCTOR):
      push = false;
    build_structure: {
      c = m->clause->external_references[*m->program_counter++].value;
      uint8_t arity = *m->program_counter++;
      word_t *p = new_global(m, (size_t)arity + 1);
      if (p == NULL)
        goto fail;
      p[0] = c;
      *m->data = MAKE_COMPOUND(p);
      if (push && !push_context(m))
        goto fail;
      m->data = p + 1;
      m->mode = MODE_COPY;
      break;
    }
    case DISPATCH(MODE_COPY, OPCODE_CONSLIST):
    case DISPATCH(MODE_ARGUMENT, OPCODE_CONSLIST):
      push = true;
      goto build_cons;
    case DISPATCH(MODE_COPY, OPCODE_LASTCONSLIST):
    case DISPATCH(MODE_ARGUMENT, OPCODE_LASTCONSLIST):
      push = false;
    build_cons: {
      word_t *p = new_global(m, 2);
      if (p == NULL)
        goto fail;
      *m->data = MAKE_COMPOUND(p);
      if (push && !push_context(m))
        goto fail;
      m->data = p;
      m->mode = MODE_COPY;
      break;
    }

      ANY_MODE(OPCODE_POP) : if (m->scratchpad_top == m->scratchpad) {
        m->error = "pop with empty scratchpad stack";
        return ZIP_ERROR;
      }
      m->scratchpad_top--;
      m->mode = m->scratchpad_top->mode;
      m->data = m->scratchpad_top->data;
      break;

      ANY_MODE(OPCODE_RETURN)
          : m->current_frame[FRAME_SIZE] = *m->program_counter++;
    exit:
      m->program_counter =
          (const uint8_t *)m->current_frame[FRAME_CONTINUATION];
      m->current_frame = (word_t *)m->current_frame[FRAME_CONTINUATION_FRAME];
      m->clause = (const zip_clause_t *)m->current_frame[FRAME_CLAUSE];
      goto body;
      ANY_MODE(OPCODE_ARGMODE)
          : ANY_MODE(OPCODE_ENTER)
          : m->current_frame[FRAME_SIZE] = *m->program_counter++;
    body:
      m->callee_frame = frame_top(m);
      if ((size_t)(m->callee_frame - m->local_stack) + FRAME_ARGUMENTS +
              MAX_ARITY >
          ZIP_LOCAL_STACK_WORDS) {
        m->overflow = ZIP_OVERFLOW_LOCAL;
        goto fail;
      }
      m->mode = MODE_ARGUMENT;
      m->data = m->callee_frame + FRAME_ARGUMENTS;
      m->scratchpad_top = m->scratchpad;
      break;

      ANY_MODE(OPCODE_CALL) : {
        const zip_procedure_t *procedure =
            m->clause->external_references[*m->program_counter++].procedure;
        word_t *f = m->callee_frame;
        if (procedure->builtin == zip_call) {
          m->builtin = procedure;
          if ((procedure = resolve_call(m, f + FRAME_ARGUMENTS)) == NULL)
            goto fail;
        }
        if (procedure->builtin != NULL) {
          m->builtin = procedure;
          if (!procedure->builtin(m, f + FRAME_ARGUMENTS))
            goto fail;
          goto body;
        }
        f[FRAME_CONTINUATION] = (word_t)m->program_counter;
        f[FRAME_CONTINUATION_FRAME] = (word_t)m->current_frame;
        if (!enter_procedure(m, f, procedure->first))
          goto fail;
        break;
      }
      ANY_MODE(OPCODE_PROCEED) : ANY_MODE(OPCODE_DEPART) : {
        const zip_procedure_t *procedure =
            m->clause->external_references[*m->program_counter++].procedure;
        m->program_counter++;
        if (procedure->builtin == zip_call) {
          m->builtin = procedure;
          procedure = resolve_call(m, m->callee_frame + FRAME_ARGUMENTS);
          if (procedure == NULL)
            goto fail;
        }
        uint8_t arity = procedure->arity;
        if (procedure->builtin != NULL) {
          m->builtin = procedure;
          if (!procedure->builtin(m, m->callee_frame + FRAME_ARGUMENTS))
            goto fail;
          goto exit;
        }
        word_t *f;
        if (m->backtrack_frame == NULL ||
            m->backtrack_frame < m->current_frame) {
          // the callee takes over this frame.
          f = m->current_frame;
          for (uint8_t i = 0; i < arity; i++)
            f[FRAME_ARGUMENTS + i] = m->callee_frame[FRAME_ARGUMENTS + i];
        } else {
          f = m->callee_frame;
          f[FRAME_CONTINUATION] = m->current_frame[FRAME_CONTINUATION];
          f[FRAME_CONTINUATION_FRAME] =
              m->current_frame[FRAME_CONTINUATION_FRAME];
        }
        if (!enter_procedure(m, f, procedure->first))
          goto fail;
        break;
      }

      ANY_MODE(OPCODE_FAIL) : goto fail;

      ANY_MODE(OPCODE_PUSHVAR) : {
        word_t w = zip_dereference(m->current_frame[*m->program_counter++]);
        if (TAG(w) != TAG_INTEGER) {
          m->builtin = NULL;
          if (TAG(w) == TAG_REFERENCE)
            zip_instantiation_error(m);
          else
            zip_evaluable_error(m, w);
          goto fail;
        }
        c = (word_t)INTEGER_VALUE(w);
        goto push;
      }
      ANY_MODE(OPCODE_PUSHIMMED) : c = *m->program_counter++;
      goto push;
      ANY_MODE(OPCODE_PUSHCONST)
          : c = (word_t)INTEGER_VALUE(
                m->clause->external_references[*m->program_counter++].value);
    push:
      if (sp == ZIP_ARITHMETIC_DEPTH) {
        m->error = "arithmetic stack overflow";
        return ZIP_ERROR;
      }
      stack[sp++] = (intptr_t)c;
      break;

      ANY_MODE(OPCODE_ADD) : ANY_MODE(OPCODE_SUB) : {
        intptr_t r;
        bool overflow =
            opcode == OPCODE_ADD
                ? __builtin_add_overflow(stack[sp - 2], stack[sp - 1], &r)
                : __builtin_sub_overflow(stack[sp - 2], stack[sp - 1], &r);
        if (overflow) {
          m->builtin = NULL;
          zip_evaluation_error(m, "int_overflow");
          goto fail;
        }
        stack[--sp - 1] = r;
        break;
      }

      ANY_MODE(OPCODE_ISVAR) : {
        if (!make_integer(m, stack[--sp], &c))
          goto fail;
        if (!unify(m, m->current_frame[*m->program_counter++], c))
          goto fail;
        break;
      }
      ANY_MODE(OPCODE_ISFIRST)
          : if (!make_integer(m, stack[--sp], &c)) goto fail;
      m->current_frame[*m->program_counter++] = c;
      break;
      ANY_MODE(OPCODE_ISVOID) : sp--;
      break;

      ANY_MODE(OPCODE_LT)
          : ANY_MODE(OPCODE_LE)
          : ANY_MODE(OPCODE_GT)
          : ANY_MODE(OPCODE_GE) : ANY_MODE(OPCODE_EQ) : ANY_MODE(OPCODE_NE) : {
        intptr_t a = stack[sp - 2], b = stack[sp - 1];
        sp -= 2;
        bool holds;
        switch (opcode) {
        case OPCODE_LT:
          holds = a < b;
          break;
        case OPCODE_LE:
          holds = a <= b;
          break;
        case OPCODE_GT:
          holds = a > b;
          break;
        case OPCODE_GE:
          holds = a >= b;
          break;
        case OPCODE_EQ:
          holds = a == b;
          break;
        default:
          holds = a != b;
          break;
        }
        if (!holds)
          goto fail;
        break;
      }

      // Between goals, after a neck: the next goal's frame may now go lower.
      ANY_MODE(OPCODE_CUT) : {
        word_t *b = (word_t *)m->current_frame[FRAME_PREVIOUS_CHOICE];
        if (b != m->backtrack_frame) {
          m->backtrack_frame = b;
          tidy_trail(m);
        }
        goto body;
      }

      ANY_MODE(OPCODE_HALT) : return ZIP_HALT;

    default:
      m->error = "illegal instruction";
      return ZIP_ERROR;
    }
    continue;

  fail:
    if (m->error != NULL)
      return ZIP_ERROR;
    if (m->overflow != ZIP_OVERFLOW_NONE && !throw_overflow(m))
      return ZIP_ERROR;
    if (m->ball != 0) {
      sp = 0;
      if (!unwind(m))
        return m->error != NULL ? ZIP_ERROR : ZIP_THROW;
      continue;
    }
    if (!backtrack(m))
      return ZIP_FAIL;
  }
}

zip_status_t zip_redo(zip_machine_t *m) {
  if (!backtrack(m))
    return ZIP_FAIL;
  return zip_run(m);
}
