#ifndef PANIC_H
#define PANIC_H

void kernel_panic(int exception);
void init_stack_protector(void);

#endif
