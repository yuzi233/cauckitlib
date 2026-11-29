#ifndef _CACUKIT_H_
#define _CACUKIT_H_

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define MAX_EXPR_LENGTH 64

/* Error bits. Several can be set at the same time. */
#define ERR_NONE        0x00u   /* no error */
#define ERR_CHAR        0x01u   /* unrecognised character */
#define ERR_DIV_ZERO    0x02u   /* division by zero */
#define ERR_PAREN       0x04u   /* unbalanced parenthesis */
#define ERR_NUMBER      0x08u   /* malformed number */
#define ERR_RUNTIME     0x10u   /* runtime error, e.g. block stack overflow */
#define ERR_UNKNOWN     0x20u   /* unknown error */

/* Block priority: a bigger number binds tighter.
 * Parentheses do not use a number; they are enforced by the paren-stack
 * floor, which no fold is allowed to cross. */
#define CACU_PRIO_END   0       /* = */
#define CACU_PRIO_ADD   1       /* + - */
#define CACU_PRIO_MUL   2       /* * / */
#define CACU_PRIO_POW   3       /* ^ */

/* Operators and special operations.
 * Binary operators use their ASCII code. Functions are unary operations
 * applied to a whole parenthesised group, numbered from 0x80. A function is
 * evaluated when its group closes, so it binds tighter than every operator
 * outside that group, but never tighter than the parentheses themselves. */
typedef enum {
    CACU_OP_NONE = 0,
    CACU_OP_ADD  = (uint8_t)'+',
    CACU_OP_SUB  = (uint8_t)'-',
    CACU_OP_MUL  = (uint8_t)'*',
    CACU_OP_DIV  = (uint8_t)'/',
    CACU_OP_POW  = (uint8_t)'^',
    CACU_OP_END  = (uint8_t)'=',
    CACU_OP_SIN  = 0x80,
    CACU_OP_COS,
    CACU_OP_TAN
} CacuOp;

typedef struct {
    uint8_t  operation;  /* CacuOp */
    int8_t   priority;   /* CACU_PRIO_* */
    double   num_real;
    double   num_imag;
    uint32_t pos;        /* offset in the expression where this value starts;
                            for a parenthesised group it is the '(' offset */
} CacuBlock;

/* Copy expr into the internal buffer and reset all parser state.
 * The expression must end with '='. Returns ERR_NONE on success. */
uint8_t load_expr(const char *expr);

/* Returns the CacuOp of the function that s starts with,
 * or CACU_OP_NONE if s does not start with a known function name. */
uint8_t is_function(const char *s);

/* Number of characters in the name of function op, 0 if op is not a function. */
size_t function_len(uint8_t op);

/* Read one block: number[unit]operator, folding closed parenthesised groups
 * on the way. On success g_expr_index sits just past the block's operator.
 * Returns ERR_NONE on success, an error bit otherwise. */
uint8_t pop_CacuBlock(CacuBlock *block);

/* Evaluate the loaded expression. Results are written to *result_re and
 * *result_imag (either may be NULL). Returns ERR_NONE on success. */
uint8_t calculate(double *result_re, double *result_im);

/* 0-based offset, inside the loaded expression, of the character where the
 * last error was detected. Meaningful after load_expr()/calculate() reported
 * an error; equals g_expr_index at the moment of failure. */
uint32_t cacukit_get_error_pos(void);

#endif
