#include <string.h>

#include "atoms.h"

_Static_assert((ZIP_ATOMS & (ZIP_ATOMS - 1)) == 0,
               "ZIP_ATOMS must be a power of two");

#define SLOT_MASK (2 * ZIP_ATOMS - 1)

static uint32_t hash(const char *name, size_t length) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < length; i++) {
    h ^= (uint8_t)name[i];
    h *= 16777619u;
  }
  return h;
}

void zip_atoms_clear(zip_atoms_t *atoms) {
  if (atoms->count != 0)
    memset(atoms->slots, 0, sizeof atoms->slots);
  atoms->count = 0;
  atoms->bytes_used = 0;
  uint32_t nil;
  zip_atom_intern(atoms, "[]", 2, false, &nil);
}

zip_atom_result_t zip_atom_intern(zip_atoms_t *atoms, const char *name,
                                  size_t length, bool copy, uint32_t *index) {
  uint32_t s = hash(name, length) & SLOT_MASK;
  for (; atoms->slots[s] != 0; s = (s + 1) & SLOT_MASK) {
    const char *other = atoms->names[atoms->slots[s] - 1];
    if (strncmp(other, name, length) == 0 && other[length] == '\0') {
      *index = atoms->slots[s] - 1;
      return ATOM_FOUND;
    }
  }
  if (atoms->count == ZIP_ATOMS)
    return ATOM_FULL;
  if (copy) {
    if (ZIP_ATOM_BYTES - atoms->bytes_used < length + 1)
      return ATOM_FULL;
    char *p = &atoms->bytes[atoms->bytes_used];
    memcpy(p, name, length);
    p[length] = '\0';
    atoms->bytes_used += length + 1;
    name = p;
  }
  *index = atoms->count++;
  atoms->names[*index] = name;
  atoms->slots[s] = *index + 1;
  return ATOM_ADDED;
}

static uint32_t *slot_of(zip_atoms_t *atoms, uint32_t index) {
  const char *name = atoms->names[index];
  uint32_t s = hash(name, strlen(name)) & SLOT_MASK;
  while (atoms->slots[s] != 0 && atoms->slots[s] != index + 1)
    s = (s + 1) & SLOT_MASK;
  return &atoms->slots[s];
}

static bool is_copied(const zip_atoms_t *atoms, const char *name) {
  return name >= atoms->bytes && name < atoms->bytes + ZIP_ATOM_BYTES;
}

void zip_atom_pop(zip_atoms_t *atoms) {
  uint32_t index = --atoms->count;
  *slot_of(atoms, index) = 0;
  const char *name = atoms->names[index];
  if (is_copied(atoms, name))
    atoms->bytes_used = (size_t)(name - atoms->bytes);
}

void zip_atom_restore(zip_atoms_t *atoms, uint32_t index) {
  for (; atoms->count <= index; atoms->count++) {
    const char *name = atoms->names[atoms->count];
    *slot_of(atoms, atoms->count) = atoms->count + 1;
    if (is_copied(atoms, name))
      atoms->bytes_used = (size_t)(name - atoms->bytes) + strlen(name) + 1;
  }
}
