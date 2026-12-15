#include "runtime.h"
#include <float.h>
#include <math.h>
#include <limits.h>
#include <string.h>

#define DOUBLE_UNIT (UINT64_C(1) << 52)
#define DOUBLE_SIGN (UINT64_C(1) << 63)
#define DOUBLE_EXPONENT (UINT64_C(2047) << 52)
#define SINGLE_INFINITY UINT32_C(0x7f800000)

uint32_t narrow_double(uint64_t bits) {
    uint32_t sign = bits & DOUBLE_SIGN ? UINT32_C(0x80000000) : 0;
    uint64_t magnitude = bits & ~DOUBLE_SIGN;
    if (!(magnitude & DOUBLE_EXPONENT)) return 0;
    /* Round halves upward, then discard values below the normal range. */
    magnitude += UINT64_C(1) << 28;
    if (magnitude >= 1151 * DOUBLE_UNIT) return sign | SINGLE_INFINITY;
    if (magnitude < 897 * DOUBLE_UNIT) return 0;
    return sign | (uint32_t)((magnitude - 896 * DOUBLE_UNIT) >> 29);
}

void trim_decimal(char *number, unsigned flags, char conversion) {
    enum { ALTERNATE_FORM = 1 };
    if (flags & ALTERNATE_FORM) return;
    char *suffix = number + strcspn(number, "Ee");
    char *end = suffix;
    if (conversion == 'G' || conversion == 'g') {
        while (end > number && end[-1] == '0') --end;
    }
    if (end > number && end[-1] == '.') --end;
    memmove(end, suffix, strlen(suffix) + 1);
}

int write_exponent(char *dst, int exponent, int width, int capacity) {
    /* NEG on the most negative exponent retains its original bit
       pattern. The signed digit tests then select one digit. */
    unsigned magnitude = exponent < 0 ? 0u - (unsigned)exponent : (unsigned)exponent;
    int digits = exponent == INT_MIN ? 1 : magnitude >= 100 ? 3 : magnitude >= 10 ? 2 : 1;
    if (!width) width = digits == 3 ? 3 : 2;
    if (width == INT_MAX) return INT_MIN;
    if (width + 1 > capacity) return width + 1;
    if (digits > width) return digits + 1;
    *dst++ = exponent < 0 ? '-' : '+';
    memset(dst, '0', (size_t)(width - digits));
    dst += width - digits;
    /* The runtime starts at hundreds even when the exponent exceeds
       999. The first quotient is written without a modulo-ten step. */
    for (unsigned divisor = digits == 3 ? 100 : digits == 2 ? 10 : 1;
         divisor; divisor /= 10) {
        *dst++ = (char)('0' + magnitude / divisor);
        magnitude %= divisor;
    }
    return width + 1;
}

int write_decimal(char *dst, const char *digits, int point, int fraction) {
    char *out = dst;
    if (!fraction && point <= 0) *out++ = '0';
    while (point > 0) {
        *out++ = *digits ? *digits++ : '0';
        --point;
    }
    *out++ = '.';
    while (fraction > 0) {
        --fraction;
        if (point < 0) {
            *out++ = '0';
            ++point;
        } else {
            *out++ = *digits ? *digits++ : '0';
        }
    }
    return (int)(out - dst);
}

void right_align(char *dst, int length, int width) {
    int pad = width - length;
    if (pad <= 0) return;
    int sign = dst[0] == '+' || dst[0] == '-';
    int decimal = dst[sign] == '.';
    memmove(dst + pad, dst, (size_t)length);
    if (decimal) {
        if (sign) dst[pad - 1] = dst[pad];
        dst[pad - 1 + sign] = '0';
        --pad;
    }
    memset(dst, ' ', (size_t)pad);
}

int special_number(double value, char *dst) {
    if (isfinite(value)) return 0;
    if (signbit(value)) *dst++ = '-';
    strcpy(dst, isnan(value) ? "nan" : "inf");
    return 1;
}

double runtime_log(double x, enum LogBase base, LogError error) {
    if (!(x > 0)) return error(x, base);
    if (base == LOG_BINARY) return log2(x);
    if (base == LOG_DECIMAL) return log10(x);
    return log(x);
}
double runtime_ln(double x, LogError error) { return runtime_log(x, LOG_NATURAL, error); }
double runtime_log10(double x, LogError error) { return runtime_log(x, LOG_DECIMAL, error); }
double runtime_log2(double x, LogError error) { return runtime_log(x, LOG_BINARY, error); }

double runtime_floor(double x) {
    double integer;
    if (modf(x, &integer) < 0) --integer;
    return integer;
}

double scale_decimal(double x, int exponent) {
    static const struct { int exponent; double power; } factors[] = {
        {216,1e216}, {108,1e108}, {54,1e54}, {27,1e27},
        {14,1e14}, {8,1e8}, {4,1e4}, {1,10}
    };
    if (isnan(x)) x = DBL_MAX;
    else if (isinf(x)) x = copysign(DBL_MAX, x);
    unsigned remaining = exponent < 0 ? 0u - (unsigned)exponent : (unsigned)exponent;
    /* The original stores each intermediate in binary64 following
       the x87 operation. Match that rounding on extended hosts. */
    if (remaining > 308) {
        long double first = factors[0].power;
        x = (double)(exponent < 0 ? x / first : x * first);
        remaining -= (unsigned)factors[0].exponent;
    }
    double scale = 1;
    for (unsigned i = 0; remaining && isfinite(scale); ) {
        unsigned power = (unsigned)factors[i].exponent;
        if (remaining >= power) {
            scale = (double)((long double)scale * factors[i].power);
            remaining -= power;
        }
        if (power != 1) ++i;
    }
    return (double)(exponent < 0 ? (long double)x / scale : (long double)x * scale);
}

uint64_t normalize_significand(uint64_t digits, unsigned exponent) {
    if (!digits) return 0;
    while (digits < DOUBLE_UNIT) {
        digits <<= 1;
        --exponent;
    }
    unsigned round_up = 0;
    while (digits >= 2 * DOUBLE_UNIT) {
        round_up = digits & 1;
        digits >>= 1;
        ++exponent;
    }
    return ((uint64_t)exponent << 52) | ((digits + round_up) & (DOUBLE_UNIT - 1));
}

double parse_digits(const char *digits) {
    uint64_t magnitude = 0;
    while (*digits) magnitude = magnitude * 10 + (*digits++ & 15);
    uint64_t bits = normalize_significand(magnitude, 1023 + 52);
    double result;
    memcpy(&result, &bits, sizeof result);
    return result;
}

void split_double(double *fraction, double *integer) {
    *integer = *fraction;
    if (fabs(*fraction) < 1) {
        *integer = 0;
    } else if (!isfinite(*fraction) || fabs(*fraction) >= DOUBLE_UNIT) {
        *fraction = 0;
    } else {
        *integer = trunc(*fraction);
        *fraction -= *integer;
    }
}

int console_key(const ConsoleEvent *event) {
    enum { KEY_EVENT = 1, SHIFT = 16, ALT = 18 };
    return event->type == KEY_EVENT && event->pressed &&
           (event->key < SHIFT || event->key > ALT);
}

void open_console(Console *console) {
    console->lock(0);
    if (console->input == UINT32_MAX)
        console->input = console->open("conin$", UINT32_C(0x80000000), 1);
    if (console->output == UINT32_MAX)
        console->output = console->open("conout$", UINT32_C(0x40000000), 2);
    console->unlock(0);
}
uint32_t console_input(Console *console) {
    open_console(console);
    return console->input;
}
uint32_t console_output(Console *console) {
    open_console(console);
    return console->output;
}

uint32_t reserve_thread_data(uint32_t *size, uint32_t extra) {
    uint32_t offset = *size;
    *size += extra;
    return offset;
}
uint32_t stack_available(uint32_t current, uint32_t limit, uint32_t *saved_limit) {
    if (limit <= *saved_limit) *saved_limit = limit;
    return current - limit;
}
void reset_heap_block_size(uint32_t *size) { *size = 32768; }

uint16_t control_fp(int present, uint16_t value, uint16_t mask,
                    uint16_t (*read_word)(void), void (*write_word)(uint16_t)) {
    if (!present) return 0;
    uint16_t current = read_word();
    if (!mask) return current;
    write_word((current & ~mask) | (value & mask));
    return read_word();
}

void *allocate_zeroed(uint32_t count, uint32_t size, void *(*allocate)(uint32_t)) {
    uint32_t bytes = count * size;
    void *block = allocate(bytes);
    if (block) memset(block, 0, bytes);
    return block;
}
