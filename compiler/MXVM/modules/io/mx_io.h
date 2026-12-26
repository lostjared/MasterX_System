#ifndef MXVM_IO_H
#define MXVM_IO_H

#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

int64_t fsize(FILE *file);
int64_t seed_random(void);
int64_t rand_number(int64_t size);
char *mxvm_fgets(FILE *file);

#ifdef __cplusplus
}
#endif

#endif
