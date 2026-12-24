#pragma once
int up_option(const char *file, const char *name, int missing);
/* read once, at first use */
#define UP_OPTION(file, name, missing) ({ static int v_ = -1; if (v_ < 0) v_ = up_option(file, name, missing); v_; })
