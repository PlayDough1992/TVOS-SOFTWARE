#pragma once
#include <stddef.h>
#include <stdint.h>
static inline void *memset(void *d, int v, size_t n) { uint8_t *p=(uint8_t*)d; while(n--) *p++=(uint8_t)v; return d; }
static inline void *memcpy(void *d, const void *s, size_t n) { uint8_t *a=(uint8_t*)d; const uint8_t *b=(const uint8_t*)s; while(n--) *a++=*b++; return d; }
static inline void *memmove(void *d, const void *s, size_t n) {
    uint8_t *a=(uint8_t*)d; const uint8_t *b=(const uint8_t*)s;
    if (a < b) { while(n--) *a++=*b++; } else { a+=n; b+=n; while(n--) *--a=*--b; }
    return d;
}
static inline size_t strlen(const char *s) { size_t n=0; while(s[n]) n++; return n; }
static inline const char *strchr(const char *s, int c) { while(*s) { if(*s==(char)c) return s; s++; } return (c==0)?s:NULL; }
