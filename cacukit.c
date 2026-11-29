#include "cacukit.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define CACU_PI 3.14159265358979323846

#define CACU_BLOCK_MAX (MAX_EXPR_LENGTH/2)
#define CACU_PAREN_MAX CACU_BLOCK_MAX

char     g_expr[MAX_EXPR_LENGTH];
uint32_t g_expr_index;

CacuBlock g_blocks[CACU_BLOCK_MAX];
uint32_t  g_blocks_index;

/* Left-parenthesis stack. One level is pushed for every '(' and records:
 *   - where this group starts in the block stack (folding cannot cross it)
 *   - whether an odd number of unary minus signs precede the group
 *   - which function (sin/cos/tan) is attached to the group */
uint32_t g_paren[CACU_PAREN_MAX];
uint32_t g_paren_pos[CACU_PAREN_MAX];     /* offset of the '(' itself */
bool     g_paren_neg[CACU_PAREN_MAX];
uint8_t  g_paren_op[CACU_PAREN_MAX];
uint32_t g_paren_top;

uint8_t  g_error_flags=0;
uint32_t g_error_pos=0;

uint32_t cacukit_get_error_pos(void){
    return g_error_pos;
}

uint8_t load_expr(const char *expr){
    size_t len=strlen(expr);

    g_error_pos=0;

    if(len>=MAX_EXPR_LENGTH)    /* keep one byte for '\0' */
        return ERR_NUMBER;

    g_expr_index=0;
    g_blocks_index=0;
    g_paren_top=0;
    g_error_flags=ERR_NONE;
    memcpy(g_expr, expr, len+1);    /* copy the terminating '\0' as well */
    return ERR_NONE;
}

bool is_number_char(char c){
    if(c >='0' && c <='9' )
        return true;
    if(c =='.')
        return true;
    return false;
}

bool is_uint_char(char c){
    if(c=='i')
        return true;
    if(c=='p')
        return true;
    if(c=='o')
        return true;

    return false;
}

/* ==================== functions: unary special operations ==================== */

typedef struct {
    const char *name;
    uint8_t op;
} CacuFuncEntry;

/* Add a new function by adding one line here; is_function picks the
 * longest match automatically. */
static const CacuFuncEntry g_func_table[]={
    { "sin", CACU_OP_SIN },
    { "cos", CACU_OP_COS },
    { "tan", CACU_OP_TAN },
};

#define CACU_FUNC_COUNT (sizeof(g_func_table)/sizeof(g_func_table[0]))

/* Identifier characters. A function name followed by one of these does not
 * match, so "sine" is not read as "sin". */
static bool is_ident_char(char c){
    return (c>='a' && c<='z') || (c>='A' && c<='Z')
        || (c>='0' && c<='9') || c=='_';
}

uint8_t is_function(const char *s){
    uint8_t op=CACU_OP_NONE;
    size_t best=0;
    size_t len;

    if(s==NULL)
        return CACU_OP_NONE;

    len=strlen(s);              /* measure first, never read past the '\0' */
    for(size_t i=0;i<CACU_FUNC_COUNT;i++){
        size_t n=strlen(g_func_table[i].name);
        if(n<=best || n>len)
            continue;
        if(len>n && is_ident_char(s[n]))    /* "sinx" is not sin */
            continue;
        if(strncmp(s, g_func_table[i].name, n)==0){
            best=n;
            op=g_func_table[i].op;
        }
    }
    return op;
}

size_t function_len(uint8_t op){
    for(size_t i=0;i<CACU_FUNC_COUNT;i++){
        if(g_func_table[i].op==op)
            return strlen(g_func_table[i].name);
    }
    return 0;
}

/* Apply a unary special operation to (re,im) in place. */
static uint8_t apply_unary(uint8_t op,double *re,double *im){
    double a=*re;
    double b=*im;

    if(op!=CACU_OP_SIN && op!=CACU_OP_COS && op!=CACU_OP_TAN)
        return ERR_CHAR;

    if(b==0.0){                 /* real fast path: only sin/cos/tan are needed */
        switch(op){
        case CACU_OP_SIN: *re=sin(a); break;
        case CACU_OP_COS: *re=cos(a); break;
        default:          *re=tan(a); break;
        }
        *im=0.0;
        return ERR_NONE;
    }

    /* Complex arguments:
     *   sin(a+bi) = sin a*cosh b + i*cos a*sinh b
     *   cos(a+bi) = cos a*cosh b - i*sin a*sinh b
     *   tan(z)    = sin(z)/cos(z)                        */
    double sa=sin(a), ca=cos(a), shb=sinh(b), chb=cosh(b);

    switch(op){
    case CACU_OP_SIN:
        *re=sa*chb;
        *im=ca*shb;
        return ERR_NONE;
    case CACU_OP_COS:
        *re=ca*chb;
        *im=-sa*shb;
        return ERR_NONE;
    default: {
        double sr=sa*chb, si=ca*shb;
        double cr=ca*chb, ci=-sa*shb;
        double d=cr*cr+ci*ci;
        if(d==0.0)
            return ERR_DIV_ZERO;
        *re=(sr*cr+si*ci)/d;
        *im=(si*cr-sr*ci)/d;
        return ERR_NONE;
    }
    }
}

/* ==================== stack ==================== */

/* Combine (re,im) with (br,bi) using the binary operator op, in place. */
static uint8_t apply_op(uint8_t op,double *re,double *im,double br,double bi){
    double ar=*re;
    double ai=*im;

    switch(op){
    case CACU_OP_ADD:
        *re=ar+br;
        *im=ai+bi;
        return ERR_NONE;
    case CACU_OP_SUB:
        *re=ar-br;
        *im=ai-bi;
        return ERR_NONE;
    case CACU_OP_MUL:
        *re=ar*br-ai*bi;
        *im=ar*bi+ai*br;
        return ERR_NONE;
    case CACU_OP_DIV: {
        double d=br*br+bi*bi;      /* check the divisor, not the dividend */
        if(d==0.0)
            return ERR_DIV_ZERO;
        *re=(ar*br+ai*bi)/d;
        *im=(ai*br-ar*bi)/d;
        return ERR_NONE;
    }
    case CACU_OP_POW:
        if(ai!=0.0 || bi!=0.0)     /* complex power not supported yet */
            return ERR_UNKNOWN;
        *re=pow(ar,br);
        *im=0.0;
        return ERR_NONE;
    default:
        return ERR_CHAR;
    }
}

/* Start of the current parenthesis group: 0 when no group is open.
 * Priority folding is never allowed to cross this point. */
static uint32_t paren_floor(void){
    return g_paren_top ? g_paren[g_paren_top-1] : 0;
}

/* Push a new block, folding the stack top first while its priority is not
 * lower than the new block's (see the algorithm notes, section 2):
 *   top.priority >= new.priority -> evaluate the top, keep the result in
 *   place, and give it the new block's operator. */
static uint8_t push_block(CacuBlock blk){
    uint32_t floor=paren_floor();

    while(g_blocks_index>floor){
        CacuBlock *top=&g_blocks[g_blocks_index-1];
        if(top->priority<blk.priority)
            break;

        uint8_t err=apply_op(top->operation,
                             &top->num_real,&top->num_imag,
                             blk.num_real,blk.num_imag);
        if(err)
            return err;

        /* The result stays where the top was; the operator becomes the new one. */
        blk.num_real=top->num_real;
        blk.num_imag=top->num_imag;
        g_blocks_index--;                  /* top has been merged into blk */
    }

    if(g_blocks_index>=CACU_BLOCK_MAX)
        return ERR_RUNTIME;

    g_blocks[g_blocks_index++]=blk;
    return ERR_NONE;
}

/* Handle ')': fold this group into a single value, then apply the group's
 * unary minus and function.
 *
 * Inside the group push_block only folded operators that bind at least as
 * tightly as the newcomer, so the remaining blocks have strictly ascending
 * priorities, e.g. "4+8*6" leaves [4 '+'] [8 '*']. They must therefore be
 * folded from the right: value = 8*6, then 4+value. */
static uint8_t close_paren(double *re,double *im){
    uint32_t start;
    uint32_t i;
    double vre,vim;
    uint8_t op;
    bool neg;
    uint8_t err;

    if(g_paren_top==0)          /* guarded by pop_CacuBlock, kept as defence */
        return ERR_PAREN;

    g_paren_top--;
    start=g_paren[g_paren_top];
    neg=g_paren_neg[g_paren_top];
    op=g_paren_op[g_paren_top];

    if(g_blocks_index>start){   /* "(3)" holds only the value, nothing to fold */
        vre=*re;
        vim=*im;

        for(i=g_blocks_index;i>start;i--){
            CacuBlock *b=&g_blocks[i-1];
            double lr=b->num_real;      /* the block's value is the left operand */
            double li=b->num_imag;

            err=apply_op(b->operation,&lr,&li,vre,vim);
            if(err)
                return err;
            vre=lr;
            vim=li;
        }

        g_blocks_index=start;
        *re=vre;
        *im=vim;
    }

    if(op!=CACU_OP_NONE){       /* sin(...) and friends, once the group is done */
        err=apply_unary(op,re,im);
        if(err)
            return err;
    }

    if(neg){                    /* "-(1+2)": the sign applies to the whole group */
        *re=-*re;
        *im=-*im;
    }
    return ERR_NONE;
}

/* Read one number: optional sign + digits[.digits][unit]. */
static uint8_t parse_number(double *re,double *im){
    bool dot=false;
    bool negative=false;
    bool has_digit=false;
    double frac=0.1;                /* weight of the current decimal place */
    double val=0.0;

    *re=0.0;
    *im=0.0;

    while(g_expr[g_expr_index]=='-'){       /* unary minus, may be repeated */
        negative=!negative;
        g_expr_index++;
    }

    for(;;){
        char c=g_expr[g_expr_index];

        if(c=='\0')
            break;
        if(is_uint_char(c))                 /* i/p/o: the number ends here */
            break;
        if(c=='.'){
            if(dot)                         /* "1.2.3" */
                return ERR_NUMBER;
            dot=true;
            g_expr_index++;
            continue;
        }
        if(!is_number_char(c))              /* paren, function, operator */
            break;

        has_digit=true;
        if(dot){
            val+=(double)(c-'0')*frac;
            frac*=0.1;
        }else{
            val=val*10.0+(double)(c-'0');
        }
        g_expr_index++;
    }

    if(!has_digit){
        char c=g_expr[g_expr_index];

        /* A letter that is neither a unit nor a known function is a typo
         * ("abc", "sine"), not a malformed number. A lone unit such as "i"
         * is a malformed number: a unit needs a value in front of it. */
        if((c>='a' && c<='z') || (c>='A' && c<='Z'))
            return is_uint_char(c) ? ERR_NUMBER : ERR_CHAR;
        return ERR_NUMBER;                  /* "", "()" and the like */
    }

    /* unit */
    char unit=g_expr[g_expr_index];
    if(is_uint_char(unit)){
        g_expr_index++;
        switch(unit){
        case 'i':                           /* imaginary unit */
            *im=val;
            break;
        case 'p':                           /* pi */
            *re=val*CACU_PI;
            break;
        default:                            /* 'o': degrees -> radians */
            *re=val*CACU_PI/180.0;
            break;
        }
    }else{
        *re=val;
    }

    if(negative){
        *re=-*re;
        *im=-*im;
    }
    return ERR_NONE;
}

/* Read one block: number[unit]operator.
 *   - number: optional sign, integer part, optional fractional part
 *   - unit:   i (imaginary), p (pi), o (degrees -> radians)
 *   - operator: + - * / ^ =, which also sets the priority
 *   - '(' pushes a level on the paren stack, ')' folds back to its start
 *   - sin/cos/tan attach to the group that follows and are applied on close
 * Returns ERR_NONE on success, an error bit otherwise. */
uint8_t pop_CacuBlock(CacuBlock *block){
    uint8_t err;
    bool neg=false;
    uint8_t pending_op=CACU_OP_NONE;    /* function waiting for its '(' */

    block->operation=CACU_OP_NONE;
    block->priority=0;
    block->num_real=0.0;
    block->num_imag=0.0;
    block->pos=(uint32_t)g_expr_index;

    /* ---- 0. '(' , a unary minus glued to a group, and function names ---- */
    for(;;){
        char c=g_expr[g_expr_index];

        if(c=='-'){
            uint32_t look=g_expr_index;

            while(g_expr[look]=='-')    /* "--(1+2)", "---sin(30o)" */
                look++;
            if(g_expr[look]=='(' || is_function(&g_expr[look])!=CACU_OP_NONE){
                if((look-g_expr_index)&1u)      /* an odd count flips the sign */
                    neg=!neg;
                g_expr_index=look;
                continue;
            }
            break;      /* otherwise it is the sign of the number itself */
        }

        if(pending_op==CACU_OP_NONE){
            uint8_t fn=is_function(&g_expr[g_expr_index]);
            if(fn!=CACU_OP_NONE){
                g_expr_index+=function_len(fn);
                if(g_expr[g_expr_index]!='(')   /* a function needs parentheses */
                    return ERR_PAREN;
                pending_op=fn;
                continue;
            }
        }

        if(c=='('){
            if(g_paren_top>=CACU_PAREN_MAX)
                return ERR_PAREN;
            g_paren[g_paren_top]=g_blocks_index;    /* where this group starts */
            g_paren_pos[g_paren_top]=g_expr_index;  /* the '(' itself */
            g_paren_neg[g_paren_top]=neg;
            g_paren_op[g_paren_top]=pending_op;
            g_paren_top++;
            neg=false;
            pending_op=CACU_OP_NONE;
            g_expr_index++;
            continue;
        }

        break;
    }

    /* ---- 1~3. number[unit] ---- */
    block->pos=(uint32_t)g_expr_index;
    err=parse_number(&block->num_real,&block->num_imag);
    if(err)
        return err;

    /* ---- 4. any number of closing parentheses ---- */
    while(g_expr[g_expr_index]==')'){
        if(g_paren_top==0)              /* stray ')': report it where it stands */
            return ERR_PAREN;
        block->pos=g_paren_pos[g_paren_top-1];  /* the value starts at '(' */
        g_expr_index++;
        err=close_paren(&block->num_real,&block->num_imag);
        if(err)
            return err;
        /* "((1+2))" may need several rounds */
    }

    /* A value directly followed by a function name or '(' means an implicit
     * multiplication: 2sin(30o) / sin(x)cos(x) / 2(1+3). */
    if(is_function(&g_expr[g_expr_index])!=CACU_OP_NONE
       || g_expr[g_expr_index]=='('){
        block->operation=CACU_OP_MUL;
        block->priority=CACU_PRIO_MUL;
        return ERR_NONE;            /* do not advance: the group is parsed next */
    }

    /* ---- 5. operator ---- */
    char op=g_expr[g_expr_index];
    switch(op){
    case '+':               block->operation=CACU_OP_ADD; block->priority=CACU_PRIO_ADD; break;
    case '-':               block->operation=CACU_OP_SUB; block->priority=CACU_PRIO_ADD; break;
    case '*':               block->operation=CACU_OP_MUL; block->priority=CACU_PRIO_MUL; break;
    case '/':               block->operation=CACU_OP_DIV; block->priority=CACU_PRIO_MUL; break;
    case '^':               block->operation=CACU_OP_POW; block->priority=CACU_PRIO_POW; break;
    case '=':               block->operation=CACU_OP_END; block->priority=CACU_PRIO_END; break;
    case '\0':
        /* Expression ended early: a missing ')' if a group is still open,
         * otherwise a missing '='. */
        return g_paren_top ? ERR_PAREN : ERR_NUMBER;
    default:
        return ERR_CHAR;
    }

    g_expr_index++;
    return ERR_NONE;
}

/* ==================== main loop ==================== */

uint8_t calculate(double *result_re,double *result_im){
    CacuBlock block;
    uint8_t err;
    uint32_t pos=0;

    g_expr_index=0;
    g_blocks_index=0;
    g_paren_top=0;
    g_error_flags=ERR_NONE;
    g_error_pos=0;

    if(result_re)
        *result_re=0.0;
    if(result_im)
        *result_im=0.0;

    for(;;){
        err=pop_CacuBlock(&block);
        if(err){
            pos=g_expr_index;       /* the parser stopped at the offending char */
            goto fail;
        }

        /* '=' has the lowest priority, so pushing it folds the whole stack */
        err=push_block(block);
        if(err){
            pos=block.pos;          /* where the offending value starts */
            goto fail;
        }
        if(block.operation==CACU_OP_END)
            break;
    }

    if(g_paren_top!=0){         /* a group is still open at '=' */
        err=ERR_PAREN;
        pos=g_expr_index;
        goto fail;
    }
    if(g_expr[g_expr_index]!='\0'){    /* something follows '=' */
        err=ERR_CHAR;
        pos=g_expr_index;
        goto fail;
    }
    if(g_blocks_index!=1){
        err=ERR_RUNTIME;
        pos=g_expr_index;
        goto fail;
    }

    if(result_re)
        *result_re=g_blocks[0].num_real;
    if(result_im)
        *result_im=g_blocks[0].num_imag;
    return ERR_NONE;

fail:
    g_error_flags|=err;
    g_error_pos=pos;
    return g_error_flags;
}
