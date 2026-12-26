/* Copyright 2021 QMK
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

#include <transactions.h>

// initiator is transaction start side
void soft_serial_initiator_init(void);
// target is interrupt accept side
void soft_serial_target_init(void);
// Starts the target (slave) responder thread without re-initializing the
// driver; used for runtime split role switches (dual-host arbitration).
void soft_serial_target_thread_start(void);

#ifdef EH_DUAL_HOST_REQUIRE_PEER
// Full-duplex disconnected initiators announce the preferred USB master.
void soft_serial_dual_host_announce(bool left);
bool soft_serial_dual_host_peer_announced(bool peer_left);
#endif

bool soft_serial_transaction(int sstd_index);

#ifdef SERIAL_DEBUG
#    include <debug.h>
#    include <print.h>
#    define serial_dprintf(...) dprintf(__VA_ARGS__)
#else
#    define serial_dprintf(...) \
        do {                    \
        } while (0)
#endif
