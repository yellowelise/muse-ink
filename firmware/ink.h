#pragma once
#include <stdbool.h>
#include "cJSON.h"
#ifdef __cplusplus
extern "C" {
#endif
void ink_hold(void);
void ink_start(void);
bool ink_handles(const char *command);
cJSON *ink_command(const char *command, cJSON *params);
#ifdef __cplusplus
}
#endif
