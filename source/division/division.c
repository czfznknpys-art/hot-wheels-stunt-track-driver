#include "division.h"
#include <math.h>

/* Explicit integer bit and exponent bias of the 80-bit register format.
   All arithmetic here uses the default x87 precision and nearest-even mode. */
#define UNIT (UINT64_C(1) << 63)
enum { BIAS=16383, SPECIAL=32767, SIGN=32768 };

static Extended80 pack80(uint64_t m, int e, unsigned sign, int round_up)
{
    if (round_up && ++m == 0) {
        m = UNIT;
        ++e;
    }
    if (e >= SPECIAL) { m = UNIT; e = SPECIAL; }
    if (m < UNIT) e = 0;
    return (Extended80){m, (uint16_t)(sign | e)};
}

/* Watcom scales both operands before dividing for five Pentium FDIV
   mantissa patterns. The multiplication rounds before the division. */
static Extended80 scale(Extended80 x, int up)
{
    int e = x.se & SPECIAL;
    if (!x.m || e==SPECIAL) return x;
    uint64_t low = x.m << 4;
    unsigned high = x.m >> 60;
    if (up) {
        low += x.m;
        high += low < x.m;
    } else {
        high -= low < x.m;
        low -= x.m;
    }
    if (!e) e = 1;
    unsigned bits = 4;
    if (high < 8 && e > 1) { --bits; --e; }
    if (high >= 16) { ++bits; ++e; }
    uint64_t m = ((uint64_t)high << (64-bits)) | (low >> bits);
    unsigned half = 1u << (bits-1);
    unsigned tail = low & (2*half-1);
    return pack80(m,e,x.se & SIGN,tail>half || (tail==half && (m&1)));
}

static int normalize(uint64_t *m, int e)
{
    if (!e) e=1;
    while (!(*m & UNIT)) { *m <<= 1; --e; }
    return e;
}

static Extended80 quotient(Extended80 a, Extended80 b, int workaround)
{
    unsigned sign = (a.se ^ b.se) & SIGN;
    int ae = a.se & SPECIAL, be = b.se & SPECIAL;
    if (workaround && b.m && be != SPECIAL) {
        uint64_t n = b.m;
        normalize(&n,be);
        unsigned pattern = (n >> 59) & 15;
        if (((n >> 56) & 7)==7 && pattern%3==1) {
            a = scale(a,ae==1);
            b = scale(b,ae==1);
            ae = a.se & SPECIAL;
            be = b.se & SPECIAL;
        }
    }
    if (ae==SPECIAL && a.m!=UNIT) { a.m |= UNIT>>1; return a; }
    if (be==SPECIAL && b.m!=UNIT) { b.m |= UNIT>>1; return b; }
    if ((!a.m && !b.m) || (ae==SPECIAL && be==SPECIAL))
        return (Extended80){UNIT | (UNIT>>1),SIGN | SPECIAL};
    if (ae==SPECIAL || !b.m) return pack80(UNIT,SPECIAL,sign,0);
    if (!a.m || be==SPECIAL) return pack80(0,0,sign,0);

    int e = normalize(&a.m,ae) - normalize(&b.m,be) + BIAS;
    uint64_t rem = a.m;
    if (rem < b.m) { --e; rem <<= 1; }
    rem -= b.m;
    /* The leading bit is known. Generate only the bits that survive
       underflow, then compare the exact remainder with half a unit. */
    if (e < -63) return pack80(0,0,sign,0);
    if (e == -63) return pack80(0,0,sign,rem!=0);
    uint64_t q = 1;
    for (int i=0; i<(e>0 ? 63 : 62+e); ++i) {
        q <<= 1;
        if (rem >= b.m-rem) {
            rem = rem - (b.m-rem);
            ++q;
        } else rem <<= 1;
    }
    return pack80(q,e>0?e:1,sign,rem>b.m-rem || (rem==b.m-rem && (q&1)));
}

enum DivisionResult divide_registers80(DivisionStack80 *stack, unsigned selector)
{
    if (selector>=64 || stack->top>=8) return DIVISION_BAD_INDEX;
    unsigned top=stack->top, other=(top+selector/8)&7, mode=selector&7;
    if (mode==1 || mode==3) return DIVISION_INT6;
    unsigned first = mode==0 || mode>=6 ? top : other;
    unsigned second = first==top ? other : top;
    stack->reg[mode<4 ? top : other] = quotient(stack->reg[first],stack->reg[second],other!=top);
    if (mode&1) stack->top=(top+1)&7;
    return DIVISION_OK;
}

/* Legacy adapter for callers passing native floating-point values. */
static Extended80 from_native(long double value)
{
    unsigned sign = signbit(value) ? SIGN : 0;
    if (isnan(value)) return pack80(UNIT | (UNIT>>1),SPECIAL,sign,0);
    if (isinf(value)) return pack80(UNIT,SPECIAL,sign,0);
    if (!value) return pack80(0,0,sign,0);
    int exp;
    long double fraction=frexpl(fabsl(value),&exp);
    int e=exp+BIAS-1;
    if (e>=SPECIAL) return pack80(UNIT,SPECIAL,sign,0);
    long double scaled=ldexpl(fraction,e>0 ? 64 : 63+e);
    uint64_t m=(uint64_t)scaled;
    return pack80(m,e>0 ? e : 1,sign,scaled-m>0.5L || (scaled-m==0.5L && (m&1)));
}

enum DivisionResult divide_registers(DivisionStack *stack, unsigned selector)
{
    unsigned top=stack->top, other=(top+selector/8)&7, mode=selector&7;
    if (selector>=64 || top>=8) return DIVISION_BAD_INDEX;
    if (mode==1 || mode==3) return DIVISION_INT6;
    DivisionStack80 raw;
    raw.top=top;
    raw.reg[top]=from_native(stack->reg[top]);
    raw.reg[other]=from_native(stack->reg[other]);
    enum DivisionResult result=divide_registers80(&raw,selector);
    unsigned dst=mode<4 ? top : other;
    Extended80 x=raw.reg[dst];
    int e=x.se & SPECIAL;
    long double v=e==SPECIAL ? (x.m==UNIT ? INFINITY : NAN)
                             : ldexpl((long double)x.m,(e?e:1)-BIAS-63);
    stack->reg[dst]=(x.se & SIGN) ? -v : v;
    stack->top=raw.top;
    return result;
}
