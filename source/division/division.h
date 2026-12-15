#ifndef STUNT_DIVISION_H
#define STUNT_DIVISION_H
#include <stdint.h>
typedef struct { uint64_t m; uint16_t se; } Extended80;
typedef struct { Extended80 reg[8]; unsigned top; } DivisionStack80;
typedef struct { long double reg[8]; unsigned top; } DivisionStack;
enum DivisionResult { DIVISION_OK, DIVISION_INT6, DIVISION_BAD_INDEX };
enum DivisionResult divide_registers(DivisionStack *stack, unsigned selector);
enum DivisionResult divide_registers80(DivisionStack80 *stack, unsigned selector);
#endif
