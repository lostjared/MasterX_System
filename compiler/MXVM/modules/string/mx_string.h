#ifndef MXVM_STRING_H
#define MXVM_STRING_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int64_t strfind(const char *src, const char *search, long start);
int64_t substr(char *dest, int64_t size, const char *src, int64_t pos, int64_t len);
int64_t strat(const char *src, int64_t index);
int64_t pos(const char *substr, const char *text);
char *copy(const char *text, int64_t index, int64_t count);
char *insert(const char *source, const char *dest, int64_t index);
char *delete_str(const char *text, int64_t index, int64_t count);
char *inttostr(int64_t value);
char *realtostr(double value);
int64_t strtoint(const char *text);

#ifdef __cplusplus
}
#endif

#endif
