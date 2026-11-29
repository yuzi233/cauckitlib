/* Test suite for CacuKit.
 *
 * Build & run:
 *   gcc -std=c99 -Wall -Wextra -I. test_cacukit.c cacukit.c -lm -o test_cacukit
 *   ./test_cacukit
 *
 * Every case is (expression, expected real, expected imag, expected error).
 * A case with expected error ERR_NONE must match the value within 1e-9;
 * otherwise the returned error, and optionally the error position, must match.
 */
#include <math.h>
#include <stdio.h>
#include "cacukit.h"

#define TOL 1e-9
#define POS_ANY 0xFFFFFFFFu    /* use as pos to skip the position check */

typedef struct {
    const char *expr;
    double re;
    double im;
    uint8_t err;
    uint32_t pos;
} Case;

static const Case g_cases[]={
    /* ---- basic arithmetic and priority ---- */
    { "1+2=",                 3.0,        0.0, ERR_NONE, 0 },
    { "1-2*3+4=",            -1.0,        0.0, ERR_NONE, 0 },
    { "2*3+4*5=",            26.0,        0.0, ERR_NONE, 0 },
    { "10/4=",                2.5,        0.0, ERR_NONE, 0 },
    { "7/2*2=",               7.0,        0.0, ERR_NONE, 0 },
    { "100-50-25=",          25.0,        0.0, ERR_NONE, 0 },
    { "8/4/2=",               1.0,        0.0, ERR_NONE, 0 },
    { "2^10=",             1024.0,        0.0, ERR_NONE, 0 },
    { "2^0.5=",  1.4142135623730951,      0.0, ERR_NONE, 0 },
    { "2*(1+3)^2=",          32.0,        0.0, ERR_NONE, 0 },

    /* ---- signs ---- */
    { "-5=",                 -5.0,        0.0, ERR_NONE, 0 },
    { "1--3=",                4.0,        0.0, ERR_NONE, 0 },
    { "1+-3=",               -2.0,        0.0, ERR_NONE, 0 },
    { "2*-3=",               -6.0,        0.0, ERR_NONE, 0 },
    { "--5=",                 5.0,        0.0, ERR_NONE, 0 },

    /* ---- decimals ---- */
    { "3.5+1.5=",             5.0,        0.0, ERR_NONE, 0 },
    { ".5+.5=",               1.0,        0.0, ERR_NONE, 0 },
    { "1.25*4=",              5.0,        0.0, ERR_NONE, 0 },
    { "0.1+0.2=",             0.3,        0.0, ERR_NONE, 0 },

    /* ---- units: p (pi), o (degrees), i (imaginary) ---- */
    { "1p=",    3.1415926535897931,       0.0, ERR_NONE, 0 },
    { "180o=",  3.1415926535897931,       0.0, ERR_NONE, 0 },
    { "90o=",   1.5707963267948966,       0.0, ERR_NONE, 0 },
    { "2i=",                  0.0,        2.0, ERR_NONE, 0 },
    { "1+2i=",                1.0,        2.0, ERR_NONE, 0 },

    /* ---- complex arithmetic ---- */
    { "(1+2i)*(1-2i)=",       5.0,        0.0, ERR_NONE, 0 },
    { "(1+2i)*(1-1i)=",       3.0,        1.0, ERR_NONE, 0 },
    { "(1+2i)/(1-1i)=",      -0.5,        1.5, ERR_NONE, 0 },
    { "1/1i=",                0.0,       -1.0, ERR_NONE, 0 },
    { "(3+4i)-(3+4i)=",       0.0,        0.0, ERR_NONE, 0 },

    /* ---- parentheses ---- */
    { "(1+2)*3=",             9.0,        0.0, ERR_NONE, 0 },
    { "((1+2)*(3+4))/2=",    10.5,        0.0, ERR_NONE, 0 },
    { "1+(2*(3+(4*5)))=",    47.0,        0.0, ERR_NONE, 0 },
    { "((((1))))=",           1.0,        0.0, ERR_NONE, 0 },
    { "-(1+2)=",             -3.0,        0.0, ERR_NONE, 0 },
    { "--(1+2)=",             3.0,        0.0, ERR_NONE, 0 },
    { "(1+2)*-3=",           -9.0,        0.0, ERR_NONE, 0 },

    /* ---- runs of unary minus in front of a group ---- */
    { "--(1+2)=",             3.0,        0.0, ERR_NONE, 0 },
    { "---(1+2)=",           -3.0,        0.0, ERR_NONE, 0 },
    { "--sin(30o)=",          0.5,        0.0, ERR_NONE, 0 },
    { "-(-(5))=",             5.0,        0.0, ERR_NONE, 0 },
    { "2^3^2=",              64.0,        0.0, ERR_NONE, 0 },   /* left to right */

    /* ---- implicit multiplication ---- */
    { "2(1+3)=",              8.0,        0.0, ERR_NONE, 0 },
    { "(1+2)(3+4)=",         21.0,        0.0, ERR_NONE, 0 },
    { "2sin(30o)+1=",         2.0,        0.0, ERR_NONE, 0 },
    { "sin(30o)cos(60o)=",   0.25,        0.0, ERR_NONE, 0 },

    /* ---- functions ---- */
    { "sin(0)=",              0.0,        0.0, ERR_NONE, 0 },
    { "cos(0o)=",             1.0,        0.0, ERR_NONE, 0 },
    { "sin(30o)=",            0.5,        0.0, ERR_NONE, 0 },
    { "cos(60o)=",            0.5,        0.0, ERR_NONE, 0 },
    { "tan(45o)=",            1.0,        0.0, ERR_NONE, 0 },
    { "sin(90o)=",            1.0,        0.0, ERR_NONE, 0 },
    { "sin(30o)^2=",         0.25,        0.0, ERR_NONE, 0 },
    { "sin(1+2)=",  0.1411200080598672,   0.0, ERR_NONE, 0 },
    { "sin((1+2)*2)=", -0.27941549819892586, 0.0, ERR_NONE, 0 },
    { "sin(cos(0o))=", 0.8414709848078965, 0.0, ERR_NONE, 0 },
    { "-sin(30o)=",          -0.5,        0.0, ERR_NONE, 0 },
    { "(1+2)*sin(90o)/3=",    1.0,        0.0, ERR_NONE, 0 },
    { "sin(2i)=",             0.0,  3.626860407847019, ERR_NONE, 0 },

    /* ---- errors: codes ---- */
    { "1/0=",                 0.0,        0.0, ERR_DIV_ZERO, POS_ANY },
    { "(1+2=",                0.0,        0.0, ERR_PAREN,    POS_ANY },
    { "1+2)=",                0.0,        0.0, ERR_PAREN,    3 },
    { "()=",                  0.0,        0.0, ERR_NUMBER,   1 },
    { "sin 30o=",             0.0,        0.0, ERR_PAREN,    POS_ANY },
    { "sin(1+2",              0.0,        0.0, ERR_PAREN,    POS_ANY },
    { "sin=1",                0.0,        0.0, ERR_PAREN,    POS_ANY },
    { "1+2",                  0.0,        0.0, ERR_NUMBER,   POS_ANY },
    { "=",                    0.0,        0.0, ERR_NUMBER,   POS_ANY },
    { "1+2=x=",               0.0,        0.0, ERR_CHAR,     POS_ANY },
    { "abc=",                 0.0,        0.0, ERR_CHAR,     POS_ANY },
    { "1.2.3=",               0.0,        0.0, ERR_NUMBER,   POS_ANY },
    { "1 2=",                 0.0,        0.0, ERR_CHAR,     POS_ANY },
    { "i=",                   0.0,        0.0, ERR_NUMBER,   POS_ANY },   /* bare unit */
    { "1++2=",                0.0,        0.0, ERR_NUMBER,   POS_ANY },
    { "2^=",                  0.0,        0.0, ERR_NUMBER,   POS_ANY },
    { "(1+2i)^2=",            0.0,        0.0, ERR_UNKNOWN,  POS_ANY },

    /* ---- errors: positions ---- */
    { "1/0=",                 0.0,        0.0, ERR_DIV_ZERO, 2 },   /* the divisor */
    { "10/(2-2)=",            0.0,        0.0, ERR_DIV_ZERO, 3 },   /* start of the group block */
    { "1+2=x=",               0.0,        0.0, ERR_CHAR,     4 },   /* the trailing 'x' */
    { "sine(1)=",             0.0,        0.0, ERR_CHAR,     0 },   /* 's', no such function */
};

#define CASE_COUNT (sizeof(g_cases)/sizeof(g_cases[0]))

static int near(double a,double b){
    double d=a-b;
    if(d<0)
        d=-d;
    return d<=(TOL*(1.0+(a<0?-a:a)));
}

int main(void){
    unsigned i;
    unsigned failed=0;

    for(i=0;i<CASE_COUNT;i++){
        const Case *c=&g_cases[i];
        double re=123.0, im=456.0;
        uint8_t err;
        int ok;

        (void)load_expr(c->expr);
        err=calculate(&re,&im);

        if(c->err==ERR_NONE){
            ok = (err==ERR_NONE) && near(re,c->re) && near(im,c->im);
        }else if(c->pos!=POS_ANY){
            ok = (err==c->err) && (cacukit_get_error_pos()==c->pos);
        }else{
            ok = (err==c->err);
        }

        if(ok){
            if(err==ERR_NONE)
                printf("PASS  %-22s -> %.10g%+.10gi\n",c->expr,re,im);
            else
                printf("PASS  %-22s -> err 0x%02X at %u\n",
                       c->expr,err,(unsigned)cacukit_get_error_pos());
        }else{
            failed++;
            if(err==ERR_NONE)
                printf("FAIL  %-22s -> %.10g%+.10gi, expected %.10g%+.10gi\n",
                       c->expr,re,im,c->re,c->im);
            else
                printf("FAIL  %-22s -> err 0x%02X at %u, expected 0x%02X at %u\n",
                       c->expr,err,(unsigned)cacukit_get_error_pos(),
                       c->err,(unsigned)c->pos);
        }
    }

    /* ---- load_expr rejects over-long input ---- */
    {
        char big[MAX_EXPR_LENGTH+8];
        unsigned k;

        for(k=0;k<sizeof(big)-1;k++)
            big[k]='1';
        big[sizeof(big)-1]='\0';

        if(load_expr(big)!=ERR_NONE){
            printf("PASS  %-22s -> too long rejected\n","len>MAX_EXPR_LENGTH");
        }else{
            failed++;
            printf("FAIL  %-22s -> not rejected\n","len>MAX_EXPR_LENGTH");
        }
    }

    printf("\n%u/%u cases passed\n",(unsigned)CASE_COUNT+1-failed,
           (unsigned)CASE_COUNT+1);
    return failed?1:0;
}
