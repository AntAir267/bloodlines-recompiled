#pragma once
int up_option(const char *file, const char *name, int missing);
/* read at first use, and again after up_options_changed() */
extern int up_options_now;
void up_options_changed(void);
#define UP_OPTION(file, name, missing) ({ static int v_, at_; if (at_ != up_options_now) at_ = up_options_now, v_ = up_option(file, name, missing); v_; })
