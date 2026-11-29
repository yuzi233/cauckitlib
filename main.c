#include <stdio.h>
#include "cacukit.h"

int main(void){
    char expr[MAX_EXPR_LENGTH];
    double re,im;
    uint8_t err;

    if(scanf("%63s",expr)!=1)
        return 1;

    if(load_expr(expr)!=ERR_NONE){
        printf("error: expression too long\n");
        return 1;
    }

    err=calculate(&re,&im);
    if(err!=ERR_NONE)
        printf("error: 0x%02X at position %u\n",
               err,(unsigned)cacukit_get_error_pos());
    else if(im==0.0)
        printf("%g\n",re);
    else
        printf("%g%+gi\n",re,im);

    return err?1:0;
}
