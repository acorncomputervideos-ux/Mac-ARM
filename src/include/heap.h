#pragma once
#include "types.h"
void   heap_init(void);
void  *kmalloc(size_t n);
void  *kzalloc(size_t n);
void   kfree(void *p);
size_t heap_bytes_in_use(void);
void   heap_report(void);   /* bytes held per caller, on the console */
