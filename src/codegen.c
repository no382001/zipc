#include <inttypes.h>
#include <stdio.h>

#include "image.h"

static const char *operand_name(zip_operand_t kind) {
  switch (kind) {
  case OPERAND_BYTE:
    return "byte";
  case OPERAND_LOCAL:
    return "local";
  case OPERAND_PROCEDURE:
    return "procedure";
  case OPERAND_CONSTANT:
    return "constant";
  case OPERAND_FUNCTOR:
    return "functor";
  }
  return "?";
}

int main(void) {
  printf("%% auto-generated from zip_opcodes in src/zip.c\n");
  printf(":- module(gen, [opcode/3, frame_arguments/1, image_magic/1, "
         "image_version/1, image_integer_bits/1, image_integer/1, image_term/2, "
         "builtin/2]).\n\n");

  printf("%% opcode(Name, Opcode, OperandKinds).\n");
  for (size_t i = 0; i < zip_opcode_count; i++) {
    const zip_opcode_info_t *info = &zip_opcodes[i];
    printf("opcode(%s, %" PRIu8 ", [", info->name, (uint8_t)info->code);
    for (uint8_t j = 0; j < info->operand_count; j++)
      printf("%s%s", j > 0 ? "," : "", operand_name(info->operands[j]));
    printf("]).\n");
  }

  printf("\n%% frame_arguments(Offset): frame offset of the first argument "
         "slot.\n");
  printf("frame_arguments(%" PRIu8 ").\n", (uint8_t)FRAME_ARGUMENTS);

  printf("\n%% auto-generated from src/image.h\n");
  printf("image_magic([");
  for (size_t i = 0; i < sizeof ZIP_IMAGE_MAGIC - 1; i++)
    printf("%s%" PRIu8, i > 0 ? "," : "", (uint8_t)ZIP_IMAGE_MAGIC[i]);
  printf("]).\n");
  printf("image_version(%" PRIu8 ").\n", (uint8_t)ZIP_IMAGE_VERSION);
  printf("image_integer_bits(%d).\n", ZIP_IMAGE_INTEGER_BITS);
  printf("image_integer(N) :- integer(N), N >= %lld, N =< %lld.\n",
         -(1LL << (ZIP_IMAGE_INTEGER_BITS - 1)),
         (1LL << (ZIP_IMAGE_INTEGER_BITS - 1)) - 1);
  printf("image_term(any, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_ANY);
  printf("image_term(nil, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_NIL);
  printf("image_term(cons, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_CONS);
  printf("image_term(integer, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_INTEGER);
  printf("image_term(procedure, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_PROCEDURE);
  printf("image_term(atom, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_ATOM);
  printf("image_term(functor, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_FUNCTOR);
  printf("image_term(builtin, %" PRIu8 ").\n", (uint8_t)IMAGE_TERM_BUILTIN);

  printf("\n%% auto-generated from zip_builtins in src/builtin.c\n");
  printf("%% builtin(Name/Arity, Index).\n");
  for (size_t i = 0; i < zip_builtin_count; i++) {
    printf("builtin(('");
    for (const char *p = zip_builtins[i].name; *p != '\0'; p++)
      printf(*p == '\\' || *p == '\'' ? "\\%c" : "%c", *p);
    printf("')/%" PRIu8 ", %zu).\n", zip_builtins[i].arity, i);
  }
  return 0;
}
