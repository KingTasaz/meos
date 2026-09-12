extern void putc(char c);
extern void print(const char *str, int length);

/*
Function Calling
integers/pointers are passed through the following registers in order:
- RDI
- RSI
- RDX
- RCX
- R8
- R9
any additional arguments are put onto the stack

Floats are put into special registers XMM0-XMM7
*/

void kernel_main(void)
{
    print("Hello from C!", 14);
}