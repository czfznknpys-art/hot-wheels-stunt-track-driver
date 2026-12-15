#ifndef STUNT_RUNTIME_H
#define STUNT_RUNTIME_H
#include <stdint.h>

uint32_t narrow_double(uint64_t bits);
void trim_decimal(char *number, unsigned flags, char conversion);
int write_exponent(char *dst, int exponent, int width, int capacity);
int write_decimal(char *dst, const char *digits, int point, int fraction);
void right_align(char *dst, int length, int width);
int special_number(double value, char *dst);
enum LogBase { LOG_BINARY=9, LOG_NATURAL, LOG_DECIMAL };
typedef double (*LogError)(double, enum LogBase);
double runtime_log(double x, enum LogBase base, LogError error);
double runtime_ln(double x, LogError error);
double runtime_log10(double x, LogError error);
double runtime_log2(double x, LogError error);
double runtime_floor(double x);
double scale_decimal(double x, int exponent);
uint64_t normalize_significand(uint64_t digits, unsigned exponent);
double parse_digits(const char *digits);
void split_double(double *fraction, double *integer);

typedef struct {
    uint16_t type, reserved;
    uint32_t pressed;
    uint16_t repeats, key, scan, character;
    uint32_t modifiers;
} ConsoleEvent;
typedef struct {
    uint32_t input, output;
    void (*lock)(unsigned);
    void (*unlock)(unsigned);
    uint32_t (*open)(const char *device, uint32_t access, uint32_t sharing);
} Console;
int console_key(const ConsoleEvent *event);
void open_console(Console *console);
uint32_t console_input(Console *console);
uint32_t console_output(Console *console);
uint32_t reserve_thread_data(uint32_t *size, uint32_t extra);
uint32_t stack_available(uint32_t current, uint32_t limit, uint32_t *saved_limit);
void reset_heap_block_size(uint32_t *size);
uint16_t control_fp(int present, uint16_t value, uint16_t mask,
                    uint16_t (*read_word)(void), void (*write_word)(uint16_t));
void *allocate_zeroed(uint32_t count, uint32_t size, void *(*allocate)(uint32_t));
#endif
