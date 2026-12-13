// Minimal interface of the recompiled program. CI copies tests/no_rom to
// build/gen in a fresh checkout. Normal builds generate these files from the ROM.
#pragma once
#include "ppc_rt.h"

void fn_FFF00100(Ctx& c);

struct FnEntry { uint32_t addr; void (*fn)(Ctx&); };
extern const FnEntry g_fn_table[];
extern const int g_fn_count;
