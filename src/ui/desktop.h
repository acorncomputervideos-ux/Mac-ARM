#pragma once
#include "types.h"

void desktop_init(uint64_t boot_el);
void desktop_run(void) __attribute__((noreturn));
/* Draw a modal system-error alert; safe to call from exception context. */
void desktop_system_error(const char *line1, const char *line2);
