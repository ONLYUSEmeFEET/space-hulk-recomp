/*
 * reimpl_registry.c - registers all Phase 2 replacement modules with ab_verify.
 */
#include "host/ab_verify.h"

void reimpl_register_math_rng_grid(void);

void reimpl_register_all(void) {
    reimpl_register_math_rng_grid();
}
