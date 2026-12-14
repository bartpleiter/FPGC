/* 6.3.1.4p1: conversion of a floating value to an integer type truncates; in-range values only */
#include <stdio.h>
int main(void) {
    double d = 255.9, n = -2.5, z = -0.5, big = 1e19;
    float f = 3.75f;
    unsigned char uc = (unsigned char)d;
    long long ll = (long long)n;
    int iz = (int)z;
    unsigned long long ull = (unsigned long long)big;
    printf("%u %lld %d %llu\n", (unsigned)uc, ll, iz, ull);
    printf("%d %d\n", (int)f, (int)(float)n);
    return 0;
}
