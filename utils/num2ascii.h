#ifndef NUM2ASCII_H
#define NUM2ASCII_H

#include <stdint.h>

int s2ascii(const char *s, char *str);
int ui2ascii(unsigned int num, char* str);
int i2ascii(int num, char* str);
int i2hex(uint64_t num, char* str);
int i2bin(int num, char* str);

#endif // NUM2ASCII_H