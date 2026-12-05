/* host_state.h - engine state snapshotting for multi-instance use. GPL-3.0-only. */
#ifndef HOST_STATE_H
#define HOST_STATE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
size_t host_state_size(void);
int    host_state_contains(const void *p);
void   host_state_save(void *dst);
void   host_state_load(const void *src);
#ifdef __cplusplus
}
#endif
#endif
