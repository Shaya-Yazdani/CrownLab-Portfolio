#ifndef CONFIG_IO_H
#define CONFIG_IO_H
#include "ga.h"
bool size_arg(const char *s,size_t *v);
bool parse_config(char **a,Config *c);
#endif
