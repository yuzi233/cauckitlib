#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include "Cacukit.h"
int main(int argc,char *argv[]){
    char expr[40];
    scanf("%s",expr);
    LoadExpr(expr);
    double  result,result_i;
    int err=Calculate(&result,&result_i);

    if(err != 0x00)
        printf("error! \n");
    else
        printf("%f ",result);
    
    
    return 0;
}