#pragma once

#include <stdatomic.h>

#define LOCK_INIT ATOMIC_FLAG_INIT

typedef atomic_flag lock_t;

void acquire(lock_t * lock);

void release(lock_t * lock);

