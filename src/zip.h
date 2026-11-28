#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "atoms.h"

typedef uintptr_t word_t;

enum {
  TAG_REFERENCE = 0,
  TAG_INTEGER = 1,
  TAG_ATOM = 2,
  TAG_COMPOUND = 3, // a cons cell, or a structure if it starts with a functor
  TAG_MASK = 3,
};

// An atom-tagged word with this bit set is a functor: never a term itself,
// only the first word of a structure.
#define FUNCTOR_BIT 4

#define TAG(w) ((w) & TAG_MASK)
#define POINTER(w) ((word_t *)((w) & ~(word_t)TAG_MASK))
#define MAKE_REFERENCE(p) ((word_t)(p))
#define MAKE_COMPOUND(p) ((word_t)(p) | TAG_COMPOUND)
#define MAKE_INTEGER(n) (((word_t)(intptr_t)(n) << 2) | TAG_INTEGER)
#define INTEGER_VALUE(w) ((intptr_t)(w) >> 2)
#define MAKE_ATOM(i) (((word_t)(i) << 3) | TAG_ATOM)
#define ATOM_INDEX(w) ((w) >> 3)
#define MAKE_FUNCTOR(i, n)                                                     \
  (((word_t)(i) << 11) | ((word_t)(n) << 3) | FUNCTOR_BIT | TAG_ATOM)
#define FUNCTOR_ATOM(w) ((w) >> 11)
#define FUNCTOR_ARITY(w) (((w) >> 3) & 0xFF)
#define IS_FUNCTOR(w)                                                          \
  (((w) & (FUNCTOR_BIT | TAG_MASK)) == (FUNCTOR_BIT | TAG_ATOM))
// A compound word is a structure when its cell starts with a functor.
#define IS_STRUCTURE(w) (IS_FUNCTOR(POINTER(w)[0]))

#define ATOM_NIL MAKE_ATOM(0)

typedef enum {
  OPCODE_VOID = 1,     // unify an anonymous variable
  OPCODE_VAR = 4,      // unify subsequent occurrence of variable
  OPCODE_FIRSTVAR = 5, // unify first occurrence of local or temporary variable
  OPCODE_POP = 7,      // complete a compound term
  OPCODE_SKIPVAR = 8,  // unify first occurrence of an argument variable
  OPCODE_FUNCTOR = 9,  // unify functor of arity n
  OPCODE_LASTFUNCTOR = 10, // unify last functor in a nested term
  OPCODE_CONSTANT = 11,    // unify constant
  OPCODE_ENTER = 12,       // the neck of a clause
  OPCODE_RETURN = 13,      // the neck of a unit clause
  OPCODE_ARGMODE = 14,     // the neck of a doublet clause
  OPCODE_DEPART = 16,      // call the last goal in a clause
  OPCODE_CALL = 17,        // call a goal
  OPCODE_PROCEED = 18,     // call the only goal in a clause
  OPCODE_FAIL = 19,        // compiled fail
  OPCODE_CUT = 20,         // remove the choice points made since the call
  OPCODE_IMMED = 27,       // unify constant small integer
  OPCODE_GLOFIRVAR = 29,   // unify first occurrence of variable in last goal
  OPCODE_GLOVAR = 30,   // unify subsequent occurrence of variable in last goal
  OPCODE_CONSLIST = 33, // unify the functor '.' of arity 2
  OPCODE_LASTCONSLIST =
      34, // unify the last functor '.' of arity 2 in a nested term
  OPCODE_CONSTNIL = 35,  // unify the constant '[]'
  OPCODE_PUSHVAR = 40,   // push the value of a local
  OPCODE_PUSHIMMED = 41, // push a small integer
  OPCODE_PUSHCONST = 42, // push an integer constant
  OPCODE_ADD = 43,
  OPCODE_SUB = 44,
  OPCODE_ISVAR = 45,   // pop, and unify with a local
  OPCODE_ISFIRST = 46, // pop into a local met for the first time
  OPCODE_ISVOID = 47,  // pop, and drop it
  OPCODE_LT = 48,      // pop two, and fail unless the first is less
  OPCODE_LE = 49,
  OPCODE_GT = 50,
  OPCODE_GE = 51,
  OPCODE_EQ = 52,
  OPCODE_NE = 53,
  OPCODE_HALT = 63, // not ZIP: return control to the host
} zip_opcode_t;

typedef enum {
  OPERAND_BYTE,      // literal 0..255
  OPERAND_LOCAL,     // frame offset from the current frame
  OPERAND_PROCEDURE, // external reference slot holding a procedure
  OPERAND_CONSTANT,  // external reference slot holding a constant word
  OPERAND_FUNCTOR,   // external reference slot holding a functor word
} zip_operand_t;

#define ZIP_MAX_OPERANDS 2

typedef struct {
  zip_opcode_t code;
  const char *name;
  uint8_t operand_count;
  zip_operand_t operands[ZIP_MAX_OPERANDS];
} zip_opcode_info_t;

extern const zip_opcode_info_t zip_opcodes[];
extern const size_t zip_opcode_count;

typedef enum { MODE_MATCH = 0, MODE_COPY = 1, MODE_ARGUMENT = 2 } zip_mode_t;

enum {
  FRAME_SIZE = 0,
  FRAME_CONTINUATION = 1,       // [CP]  where to continue on success
  FRAME_CONTINUATION_FRAME = 2, // [CL0] frame to continue in
  FRAME_ALTERNATIVE = 3,        // [BP]  next clause to try on failure
  FRAME_GLOBAL_MARK = 4,        // [G0]  global stack top at the choice point
  FRAME_PREVIOUS_CHOICE = 5,    // [BL]  previous choice point frame
  FRAME_TRAIL_MARK = 6,         // [TR0] trail top at the choice point
  FRAME_CLAUSE = 7,             // [XC]  clause running in this frame
  FRAME_ARGUMENTS = 8,
};

#define KEY_ANY ((word_t)0)
#define KEY_CONS ((word_t)TAG_COMPOUND) // a structure's key is its functor

typedef struct zip_procedure zip_procedure_t;
typedef struct zip_clause zip_clause_t;
typedef struct zip_machine zip_machine_t;

typedef bool (*zip_builtin_t)(zip_machine_t *m, word_t *arguments);

typedef union {
  word_t value;
  const zip_procedure_t *procedure;
} zip_external_reference_t;

struct zip_clause {
  const uint8_t *code;
  const zip_external_reference_t *external_references;
  word_t key;
  const zip_procedure_t *procedure;
  const zip_clause_t *next;
};

struct zip_procedure {
  const char *name;
  uint8_t arity;
  const zip_clause_t *first;
  zip_builtin_t builtin;
};

extern const zip_procedure_t zip_builtins[];
extern const size_t zip_builtin_count;

bool zip_call(zip_machine_t *m, word_t *arguments);

#ifndef ZIP_PROCEDURE_SLOTS
#define ZIP_PROCEDURE_SLOTS 256
#endif

typedef struct {
  word_t functors[ZIP_PROCEDURE_SLOTS];
  const zip_procedure_t *procedures[ZIP_PROCEDURE_SLOTS];
  const zip_procedure_t *control;
} zip_procedure_table_t;

extern const zip_procedure_t zip_control;

bool zip_procedure_add(zip_procedure_table_t *table, word_t functor,
                       const zip_procedure_t *procedure);

const zip_procedure_t *zip_procedure_find(const zip_procedure_table_t *table,
                                          word_t functor);

// ZIP_THROW: a ball no catch/3 caught, in zip_machine_t.ball.
// ZIP_ERROR: the machine cannot go on, for the reason in zip_machine_t.error.
typedef enum { ZIP_HALT, ZIP_FAIL, ZIP_THROW, ZIP_ERROR } zip_status_t;

typedef struct {
  zip_mode_t mode;
  word_t *data;
} zip_context_t;

#ifndef ZIP_LOCAL_STACK_WORDS
#define ZIP_LOCAL_STACK_WORDS 4096
#endif
#ifndef ZIP_GLOBAL_STACK_WORDS
#define ZIP_GLOBAL_STACK_WORDS 16384
#endif
#ifndef ZIP_TRAIL_WORDS
#define ZIP_TRAIL_WORDS 4096
#endif
// Room kept back so that an overflow can still be thrown as an error term.
#ifndef ZIP_GLOBAL_RESERVE
#define ZIP_GLOBAL_RESERVE 32
#endif
#ifndef ZIP_TRAIL_RESERVE
#define ZIP_TRAIL_RESERVE 8
#endif
#define ZIP_SCRATCHPAD_DEPTH 256
#define ZIP_ARITHMETIC_DEPTH 64

typedef enum {
  ZIP_OVERFLOW_NONE,
  ZIP_OVERFLOW_GLOBAL,
  ZIP_OVERFLOW_LOCAL,
  ZIP_OVERFLOW_TRAIL,
} zip_overflow_t;

struct zip_machine {
  zip_atoms_t *atoms;
  const zip_procedure_table_t *procedures;

  const uint8_t *program_counter; // [PC]
  zip_mode_t mode;                // [PM]
  const zip_clause_t *clause;     // [XC]
  word_t *data;                   // [D]  cell the next instruction works on
  word_t *callee_frame;           // [L]  frame being built for the next call
  word_t *current_frame;          // [CL]
  word_t *global_top;             // [G]
  word_t *backtrack_frame;        // [BL] newest choice point, or NULL
  word_t **trail_top;             // [TR]
  zip_context_t *scratchpad_top;

  const char *error;
  word_t ball;                    // thrown and not yet caught, or 0
  bool caught;                    // throw/1 is entering a catch's recovery
  const zip_procedure_t *builtin; // the built-in running, for error contexts
  word_t atom_mark; // its address on the trail: backtracking removes an atom
  zip_overflow_t overflow;
  bool reserve_open; // the global reserve opens only while throwing

  word_t local_stack[ZIP_LOCAL_STACK_WORDS];
  word_t global_stack[ZIP_GLOBAL_STACK_WORDS];
  word_t *trail[ZIP_TRAIL_WORDS];
  zip_context_t scratchpad[ZIP_SCRATCHPAD_DEPTH];
};

void zip_initialize(zip_machine_t *m, const zip_clause_t *query);

zip_status_t zip_run(zip_machine_t *m);
zip_status_t zip_redo(zip_machine_t *m);

word_t zip_query_variable(const zip_machine_t *m, uint8_t slot);

word_t zip_dereference(word_t w);

// Backtracking past the call removes an atom it added.
zip_atom_result_t zip_intern(zip_machine_t *m, const char *name, size_t length,
                             bool copy, uint32_t *index);

void zip_intern_error_atoms(zip_machine_t *m);
bool zip_throw(zip_machine_t *m, word_t ball);
bool zip_instantiation_error(zip_machine_t *m);
bool zip_type_error(zip_machine_t *m, const char *type, word_t culprit);
bool zip_domain_error(zip_machine_t *m, const char *domain, word_t culprit);
bool zip_evaluable_error(zip_machine_t *m, word_t culprit);
bool zip_existence_error(zip_machine_t *m, word_t goal);
bool zip_representation_error(zip_machine_t *m, const char *what);
bool zip_evaluation_error(zip_machine_t *m, const char *what);
bool zip_resource_error(zip_machine_t *m, const char *what);
bool zip_syntax_error(zip_machine_t *m, const char *what);
