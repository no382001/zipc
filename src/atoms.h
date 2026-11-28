#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef ZIP_ATOMS
#define ZIP_ATOMS 1024
#endif
#ifndef ZIP_ATOM_BYTES
#define ZIP_ATOM_BYTES 8192
#endif

typedef struct {
  const char *names[ZIP_ATOMS];
  uint32_t count;
  uint32_t slots[2 * ZIP_ATOMS];
  size_t bytes_used;
  char bytes[ZIP_ATOM_BYTES];
} zip_atoms_t;

typedef enum { ATOM_ADDED, ATOM_FOUND, ATOM_FULL } zip_atom_result_t;

void zip_atoms_clear(zip_atoms_t *atoms);

zip_atom_result_t zip_atom_intern(zip_atoms_t *atoms, const char *name,
                                  size_t length, bool copy, uint32_t *index);

void zip_atom_pop(zip_atoms_t *atoms);

// Valid only while no atom was added since zip_atom_pop.
void zip_atom_restore(zip_atoms_t *atoms, uint32_t index);

static inline const char *zip_atom_name(const zip_atoms_t *atoms,
                                        uint32_t index) {
  return atoms->names[index];
}
