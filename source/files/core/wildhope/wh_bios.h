#pragma once
#include "types.h"
struct Sh4Context;
namespace wildhope::bios {
extern bool installed;
void install();
bool trap(Sh4Context& ctx, u32 pc);
}
