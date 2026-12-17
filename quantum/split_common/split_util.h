#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "matrix.h"

extern volatile bool isLeftHand;

void split_pre_init(void);
void split_post_init(void);

bool transport_master_if_connected(matrix_row_t master_matrix[], matrix_row_t slave_matrix[]);
bool is_transport_connected(void);

// Runtime split role switch (used by dual-host arbitration).
void split_role_set_master(bool master);

void split_watchdog_init(void);
void split_watchdog_update(bool done);
void split_watchdog_task(void);
bool split_watchdog_check(void);
