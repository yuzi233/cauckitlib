# CacuKit

一个主要面向单片机的 C 语言计算器库。

## 功能

- [x] 小数、负数
- [x] 复数（实部、虚部分开存储，不依赖编译器的 `_Complex`）
- [x] 加减乘除混合运算
- [x] 单位：`i`（虚数）、`p`（π）、`o`（度）
- [x] 括号（可嵌套）
- [x] 三角函数 `sin` / `cos` / `tan`

## 算法

CacuKit 把算式切成「数字 + 运算符」的小块，只用一个固定长度的栈，从左到右扫描一遍完成计算，不用动态内存，也不用递归。

详细原理、例子和已知限制见 [算法说明](./算法说明.md)。

## 快速开始

```c
#include <stdio.h>
#include "cacukit.h"

int main(void) {
    char expr[MAX_EXPR_LENGTH] = "(1+2)*sin(30o)=";   // 算式必须以 '=' 结尾
    double real, imag;

    if (load_expr(expr) != ERR_NONE)
        return 1;

    uint8_t error = calculate(&real, &imag);
    if (error != ERR_NONE) {
        printf("error: 0x%02X\n", error);
        return 1;
    }
    printf("= %g + %gi\n", real, imag);   // = 1.5 + 0i
    return 0;
}
```

编译并跑自带的测试套件：

```bash
gcc -std=c99 -Wall -Wextra -I. test_cacukit.c cacukit.c -lm -o test_cacukit
./test_cacukit        # 80 个用例，最后打印 "80/80 cases passed"
```

> 在单片机上（如 Keil）请确保 `expr` 所在的内存能被 `cacukit.c` 访问。如果 `char expr[MAX_EXPR_LENGTH]` 无法访问，可以改用 `malloc` 分配。

## 接口

| 函数 | 说明 |
|---|---|
| `uint8_t load_expr(const char *expr)` | 加载算式并初始化，返回错误标志 |
| `uint8_t calculate(double *real, double *imag)` | 计算，返回错误标志，`ERR_NONE` 表示无错误 |
| `uint8_t is_function(const char *s)` | 识别 `sin` / `cos` / `tan`，返回函数编号 |
| `uint8_t pop_CacuBlock(CacuBlock *block)` | 切出一个块（供自定义主循环使用） |
| `uint32_t cacukit_get_error_pos(void)` | 上一次出错的位置（`expr` 里的下标） |

## 错误标志

返回值的每一位代表一种错误，可以同时出现多种：

| 标志 | 含义 |
|---|---|
| `0x01` | 未识别的字符 |
| `0x02` | 除数为 0 |
| `0x04` | 括号错误 |
| `0x08` | 数字格式错误 |
| `0x10` | 运行错误 |
| `0x20` | 未知错误 |

## TODO

### 功能

- [x] 支持括号 `(` `)`
  - [x] 遇到 `(` 时记录栈位置，遇到 `)` 时折叠到该位置
  - [x] 括号不匹配时返回 `0x04`
  - [x] 支持嵌套括号
  - [x] 一元负号贴着括号：`-(1+2)`
- [x] 支持三角函数 `sin` / `cos` / `tan`
  - [x] 让主循环能处理 `FUNCTION` 类型的块
  - [x] 复数的三角函数按 `sin(a+bi)` 正确公式计算
- [x] 括号与函数组合，例如 `2*sin(90o)+1=`
- [x] 函数参数支持完整表达式，例如 `sin(1+2)`

### Bug 修复

- [x] 同级运算符混合时结果错误，例如 `1-2*3+4=`（改为入栈时按优先级就地折叠，得 `-1`）
- [x] 括号内折叠方向错误，例如 `(4+8*6)=` 得 72 而不是 52（改为从右往左折，随机对拍发现）
- [x] 括号前的一元负号只能写一个：`--(1+2)=` 报错（改为先把连续负号读完再判断）
- [x] 拼错的函数名被当成数字错误：`sine(1)=` 返回 `0x08`（改为 `0x01`）
- [x] `load_expr` 的长度判断差一、`strncpy` 不补 `\0`
- [x] 虚数单位 `i` 的处理：实部没有清零
- [x] 每次计算前没有重置错误标志
- [x] 除零判断检查的是被除数而不是除数
- [x] 部分分支没有返回值

### 整理

- [x] 统一命名：`load_expr` / `calculate`，文件统一为 `cacukit.c` 与 `cacukit.h`
- [x] 把错误宏定义移到头文件（`ERR_*`），使用者可以直接用
- [x] `README.txt` 已删除，以本文件为准；`介绍.md` 保留
- [x] 添加测试用例（基础运算、优先级、复数、错误情况）：`test_cacukit.c`，80 个用例
- [x] 随机对拍：4000 条随机表达式与 Python 的求值结果逐一比对
- [ ] 在 PC 和单片机上分别验证
