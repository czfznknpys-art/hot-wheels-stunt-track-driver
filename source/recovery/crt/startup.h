#ifndef STUNT_CRT_STARTUP_H
#define STUNT_CRT_STARTUP_H

#include <stdint.h>

typedef struct {
    unsigned mask;
    int (*open_file)(const char *,unsigned,unsigned,unsigned,unsigned);
    int (*last_error)(void);
} CrtOpen;

/* The file table and mode array are caller-owned. publish() is the original
   descriptor allocation service. It may grow the handle table. */
typedef struct {
    CrtOpen api;
    const uint32_t *handles;
    uint32_t *modes;
    uint32_t count, limit, default_mode, serial;
    int error;
    int (*publish)(uint32_t);
    int (*terminal)(int);
    void (*console)(int,int,int);
} CrtFiles;

int crt_create(CrtOpen *,const char *,unsigned,unsigned,unsigned,unsigned);
int crt_open_shared(CrtFiles *,const char *,unsigned,unsigned,unsigned);

typedef struct {
    uint8_t *(*init_thread)(uint8_t *);
    void (*standard_handles)(void);
    const char *(*environment)(void);
    void (*module_name)(uint32_t,char *,uint32_t);
    const char *(*command_line)(void);
    uint32_t (*version)(void);
    void (*exit_process)(int);
} CrtStartupServices;

typedef struct {
    int library;
    uint8_t *thread;
    const char *environment;
    char *program, *command, *module;
    const char *arguments;
    uint8_t version_high, version_build;
    uint16_t version_low;
} CrtStartup;

const char *crt_arguments(const char *);
int crt_startup(CrtStartup *,const CrtStartupServices *,int,uint8_t *,uint32_t);
void crt_startup_release(CrtStartup *);

#endif
