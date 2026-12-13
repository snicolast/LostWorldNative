// Only the reset vector is needed to link. CI never runs this program.
#include "fns.h"

void fn_FFF00100(Ctx&) {}

const FnEntry g_fn_table[] = {{0xFFF00100u, fn_FFF00100}};
const int g_fn_count = 1;
