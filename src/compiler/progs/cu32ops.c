/* progs/cu32ops.ff is c2ff's translation of u32run and what it calls (riscv64, --page u32; its _start prints parts
   with cfpconst's show); its expect line is the output of this file built by gcc -O2 -DMAIN, the same on x86_64,
   riscv64, aarch64 and arm. Unsigned 32-bit arithmetic's wraparound, shifts and sums for -O's zero extensions
   (optu.pl, optuz.pl, optush.pl). */
typedef unsigned int u32;
typedef unsigned long long u64;
typedef int i32;
typedef long long i64;

static u32 g32 = 0x89abcdefu;
static u32 garr[8] = {1u, 0x80000000u, 0xffffffffu, 7u, 0x12345678u, 0xfffffffeu, 0x7fffffffu, 0u};
static const u32 vals[12] = {0u, 1u, 2u, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0xfffffffeu, 0x12345678u, 0x9abcdef0u, 0xdeadbeefu, 0x55555555u, 0xaaaaaaaau};

static u64 mix(u64 t, u64 v) { return t * 31u + v; }

static u64 arith(u32 a, u32 b) {
    u64 t = 0;
    u32 c;
    c = a + b; t = mix(t, c);
    c = a - b; t = mix(t, c);
    c = a * b; t = mix(t, c);
    c = a ^ b; t = mix(t, c);
    c = a & b; t = mix(t, c);
    c = a | b; t = mix(t, c);
    c = ~a; t = mix(t, c);
    c = -b; t = mix(t, c);
    c = (a + b) >> 3; t = mix(t, c);
    c = (a - b) >> 31; t = mix(t, c);
    c = (a * b) >> 16; t = mix(t, c);
    c = (a ^ b) << 5; t = mix(t, c);
    c = (a + b) << 31; t = mix(t, c);
    if (b != 0u) { c = a / b; t = mix(t, c); c = a % b; t = mix(t, c); c = (a + b) / b; t = mix(t, c); }
    t = mix(t, a < b); t = mix(t, a <= b); t = mix(t, a > b); t = mix(t, a >= b); t = mix(t, a == b); t = mix(t, a != b);
    t = mix(t, (a + b) < a); t = mix(t, (i32)a < (i32)b); t = mix(t, (a - b) > a);
    t = mix(t, (u64)a * b); t = mix(t, a + (u64)b); t = mix(t, (u64)(a + b));
    t = mix(t, (u64)(i64)(i32)a); t = mix(t, (u64)((i32)a >> 3)); t = mix(t, (u64)((i32)(a ^ b) >> 30));
    t = mix(t, (u64)(a << 3)); t = mix(t, (u64)a << 3); t = mix(t, (u64)(a >> 3) << 40);
    return t;
}

static u64 shifts(u32 x) {
    u64 t = 0;
    u32 y;
    y = x >> 1; t = mix(t, y);
    y = x >> 7; t = mix(t, y);
    y = x >> 31; t = mix(t, y);
    y = x << 1; t = mix(t, y);
    y = x << 25; t = mix(t, y);
    y = x << 31; t = mix(t, y);
    y = (x >> 7) | (x << 25); t = mix(t, y);
    y = (x >> 7 ^ x << 25) ^ (x >> 18 ^ x << 14) ^ (x >> 3); t = mix(t, y);
    y = (x << 13) >> 3; t = mix(t, y);
    y = (x >> 13) << 3; t = mix(t, y);
    t = mix(t, x << 4); t = mix(t, x >> 4);
    t = mix(t, (u64)(x << 16) + (x >> 16));
    return t;
}

static u64 varshift(u32 x, int k) {
    u64 t = 0;
    t = mix(t, x >> k); t = mix(t, x << k); t = mix(t, (x >> k) | (x << (32 - k)));
    return t;
}

static u64 locals(u64 w, u32 a) {
    u64 t = 0;
    u32 x = (u32)w;
    u32 y = (u32)(w >> 13);
    t = mix(t, x >> 3); t = mix(t, x << 3); t = mix(t, y >> 5); t = mix(t, y << 27);
    x = a; t = mix(t, x >> 1);
    x = x + 1u; t = mix(t, x); t = mix(t, x >> 1);
    x++; t = mix(t, x >> 2);
    x += a; t = mix(t, x >> 30);
    x <<= 3; t = mix(t, x >> 29);
    x >>= 2; t = mix(t, x);
    y = x - a; t = mix(t, y >> 31);
    x = 0xffffffffu; x++; t = mix(t, x >> 1); t = mix(t, x);
    x = 0xffffffffu; x = x + 1u; t = mix(t, x >> 1);
    x = 0xffffffffu; x += 2u; t = mix(t, x << 1);
    u32 arr[4];
    arr[0] = a; arr[1] = (u32)w; arr[2] = a + 0x80000000u; arr[3] = a * 3u;
    for (int i = 0; i < 4; i++) { t = mix(t, arr[i] >> 3); t = mix(t, arr[i] << 7); t = mix(t, arr[i] + arr[3 - i]); }
    t = mix(t, arr[1] + 5u); t = mix(t, arr[2] - 7u); t = mix(t, arr[2] + 0xfffffff0u); t = mix(t, (arr[3] - 1u) >> 1);
    t = mix(t, g32 + 3u); t = mix(t, g32 - 0x80000001u);
    g32 = g32 * 1664525u + 1013904223u; t = mix(t, g32 >> 5); t = mix(t, g32 << 7);
    garr[a & 7u] += a; t = mix(t, garr[a & 7u] >> 9); t = mix(t, garr[(a >> 3) & 7u] << 9);
    return t;
}

static u64 loop(u32 w) {
    u32 s = w, h = 0x6a09e667u;
    for (u32 k = 0u; k < 64u; k++) {
        u32 sig0 = (s >> 7 | s << 25) ^ (s >> 18 | s << 14) ^ (s >> 3);
        u32 sig1 = (h >> 6 | h << 26) ^ (h >> 11 | h << 21) ^ (h >> 25 | h << 7);
        s = s + sig0 + k;
        h = h + sig1 + (s & h) + (~s & w);
    }
    return mix(s, h);
}

u64 parts[5];

void u32run(void) {
    for (int i = 0; i < 12; i++) {
        parts[0] = mix(parts[0], shifts(vals[i]));
        parts[1] = mix(parts[1], locals((u64)vals[i] * 0x100000003ull, vals[i]));
        parts[2] = mix(parts[2], loop(vals[i]));
        for (int k = 1; k < 32; k += 5) parts[3] = mix(parts[3], varshift(vals[i], k));
        for (int j = 0; j < 12; j++) parts[4] = mix(parts[4], arith(vals[i], vals[j]));
    }
}

#ifdef MAIN
#include <stdio.h>
int main(void) { u32run(); for (int k = 0; k < 5; k++) printf("%lld ", (long long)parts[k]); printf("\n"); return 0; }
#endif
