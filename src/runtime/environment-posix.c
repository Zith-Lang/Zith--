#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__unix__) || defined(__APPLE__)
#define ZITH_ENVIRONMENT_POSIX 1
#else
#define ZITH_ENVIRONMENT_POSIX 0
#endif

typedef struct ZithEnvironmentSlice {
    const char *data;
    uint64_t length;
} ZithEnvironmentSlice;

static const char *program_name;
static uint64_t program_name_length;
static ZithEnvironmentSlice *argument_slices;
static uint64_t argument_count;
static int arguments_status;

void zith_environment_runtime_init(int argc, char **argv);
int zith_environment_runtime_supported(void);
const char *zith_environment_runtime_program_name_ptr(void);
uint64_t zith_environment_runtime_program_name_len(void);
void *zith_environment_runtime_arguments_ptr(void);
uint64_t zith_environment_runtime_arguments_len(void);
int zith_environment_runtime_arguments_status(void);
const char *zith_environment_runtime_getenv(const char *name);

void zith_environment_runtime_init(int argc, char **argv) {
    program_name = NULL;
    program_name_length = 0;
    argument_slices = NULL;
    argument_count = 0;
    arguments_status = 0;

#if ZITH_ENVIRONMENT_POSIX
    if (argc <= 0 || argv == NULL)
        return;

    program_name = argv[0];
    if (program_name != NULL)
        program_name_length = (uint64_t)strlen(program_name);

    argument_count = (uint64_t)(argc - 1);
    if (argument_count == 0)
        return;
    if (argument_count > (uint64_t)(SIZE_MAX / sizeof(*argument_slices))) {
        arguments_status = 1;
        argument_count = 0;
        return;
    }

    argument_slices = (ZithEnvironmentSlice *)malloc(
        (size_t)argument_count * sizeof(*argument_slices));
    if (argument_slices == NULL) {
        arguments_status = 1;
        argument_count = 0;
        return;
    }
    for (uint64_t index = 0; index < argument_count; ++index) {
        const char *argument = argv[index + 1];
        argument_slices[index].data = argument;
        argument_slices[index].length =
            argument == NULL ? 0 : (uint64_t)strlen(argument);
    }
#else
    (void)argc;
    (void)argv;
#endif
}

int zith_environment_runtime_supported(void) {
    return ZITH_ENVIRONMENT_POSIX;
}

const char *zith_environment_runtime_program_name_ptr(void) {
    return program_name;
}

uint64_t zith_environment_runtime_program_name_len(void) {
    return program_name_length;
}

void *zith_environment_runtime_arguments_ptr(void) {
    return argument_slices;
}

uint64_t zith_environment_runtime_arguments_len(void) {
    return argument_count;
}

int zith_environment_runtime_arguments_status(void) {
    return arguments_status;
}

const char *zith_environment_runtime_getenv(const char *name) {
#if ZITH_ENVIRONMENT_POSIX
    return getenv(name);
#else
    (void)name;
    return NULL;
#endif
}
