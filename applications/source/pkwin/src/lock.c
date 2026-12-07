#include <stdio.h>
#include <time.h>

#include <lock.h>

void acquire(lock_t * lock) {
    while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire)) {
        __builtin_ia32_pause();
        nanosleep(1);
    }
}

void release(lock_t * lock) {
    atomic_flag_clear_explicit(lock, memory_order_release);
}
