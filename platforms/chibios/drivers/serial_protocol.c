// Copyright 2022 Stefan Kerkmann
// SPDX-License-Identifier: GPL-2.0-or-later

#include <ch.h>

#include "serial.h"
#include "serial_protocol.h"
#include "synchronization_util.h"
#ifdef PHENOM_SPLIT_TARGET_UNLOCKED_UART
#    include <string.h>
#endif

static inline bool initiate_transaction(uint8_t transaction_id);
static inline bool react_to_transaction(void);

/**
 * @brief This thread runs on the slave and responds to transactions initiated
 * by the master.
 */
static THD_WORKING_AREA(waSlaveThread, 1024);
static THD_FUNCTION(SlaveThread, arg) {
    (void)arg;
    chRegSetThreadName("split_protocol_tx_rx");

    while (true) {
        if (unlikely(!react_to_transaction())) {
            /* Clear the receive queue, to start with a clean slate.
             * Parts of failed transactions or spurious bytes could still be in it. */
            serial_transport_driver_clear();
        }
    }
}

/**
 * @brief Slave specific initializations.
 */
static bool slave_thread_started = false;

// Starts the responder thread on its own, without re-initializing the PIO
// state machines. Used by runtime split role switches (dual-host arbitration)
// where the hardware is already in the target role's state.
void soft_serial_target_thread_start(void) {
    if (slave_thread_started) {
        return;
    }
    slave_thread_started = true;
    chThdCreateStatic(waSlaveThread, sizeof(waSlaveThread), HIGHPRIO, SlaveThread, NULL);
}

void soft_serial_target_init(void) {
    serial_transport_driver_slave_init();
    soft_serial_target_thread_start();
}

/**
 * @brief Master specific initializations.
 */
void soft_serial_initiator_init(void) {
    serial_transport_driver_master_init();
}

#ifdef EH_DUAL_HOST_REQUIRE_PEER
_Static_assert(NUM_TOTAL_TRANSACTIONS < 0x80, "Dual-host announcements must be outside the transaction and handshake range");
static const uint8_t dual_host_announcement[2][4] = {
    {0xFE, 0xB7, 0xD5, 0xE9}, // right
    {0xFE, 0xB7, 0xD5, 0xC6}, // left
};

void soft_serial_dual_host_announce(bool left) {
    (void)serial_transport_send(dual_host_announcement[left], sizeof(dual_host_announcement[left]));
}

bool soft_serial_dual_host_peer_announced(bool peer_left) {
    // Called only outside normal transactions by the non-preferred initiator.
    // Don't consume a partial frame. Skip possible leftover bytes at the front
    // of the joined eight-byte PIO RX FIFO without adding a receive timeout.
    uint8_t window[4];
    if (!serial_transport_try_receive(window, sizeof(window))) return false;
    const uint8_t *expected = dual_host_announcement[peer_left];
    for (unsigned offset = 0;; ++offset) {
        if (window[0] == expected[0] && window[1] == expected[1] && window[2] == expected[2] && window[3] == expected[3]) return true;
        if (offset == 4) return false;
        window[0] = window[1];
        window[1] = window[2];
        window[2] = window[3];
        if (!serial_transport_try_receive(&window[3], 1)) return false;
    }
}
#endif

/**
 * @brief React to transactions started by the master.
 */
static inline bool react_to_transaction(void) {
    uint8_t transaction_id = 0;
    /* Wait until there is a transaction for us. */
    if (unlikely(!serial_transport_receive_blocking(&transaction_id, sizeof(transaction_id)))) {
        return false;
    }

    /* Sanity check that we are actually responding to a valid transaction. */
    if (unlikely(transaction_id >= NUM_TOTAL_TRANSACTIONS)) {
        return false;
    }

#ifdef PHENOM_SPLIT_TARGET_UNLOCKED_UART
    /* Only the serial target thread uses this scratch. Its capacity covers
     * either direction; a complete request is published before reuse. */
    static uint8_t wire[sizeof(split_shared_memory_t)];
    split_transaction_desc_t snapshot;
    {
        split_shared_memory_lock_autounlock();
        snapshot = split_transaction_table[transaction_id];
    }
    const split_transaction_desc_t *transaction = &snapshot;
    const size_t request_len = transaction->initiator2target_buffer_size;
    const size_t response_len = transaction->target2initiator_buffer_size;
    if ((request_len && transaction->initiator2target_offset + request_len > sizeof(wire)) ||
        (response_len && transaction->target2initiator_offset + response_len > sizeof(wire))) {
        return false;
    }
#else
    split_shared_memory_lock_autounlock();
    split_transaction_desc_t* transaction = &split_transaction_table[transaction_id];
#endif

    /* Send back the handshake which is XORed as a simple checksum,
     to signal that the slave is ready to receive possible transaction buffers  */
    transaction_id ^= NUM_TOTAL_TRANSACTIONS;
    if (unlikely(!serial_transport_send(&transaction_id, sizeof(transaction_id)))) {
        return false;
    }

#ifdef PHENOM_SPLIT_TARGET_UNLOCKED_UART
    if (request_len && !serial_transport_receive(wire, request_len)) {
        return false;
    }
    {
        split_shared_memory_lock_autounlock();
        if (request_len) memcpy(split_trans_initiator2target_buffer(transaction), wire, request_len);
        /* QMK callbacks still own the mutex and see the original shared
         * buffers and callback argument contract. */
        if (transaction->slave_callback) {
            transaction->slave_callback(request_len, split_trans_initiator2target_buffer(transaction), request_len, split_trans_target2initiator_buffer(transaction));
        }
        if (response_len) memcpy(wire, split_trans_target2initiator_buffer(transaction), response_len);
    }
    if (response_len && !serial_transport_send(wire, response_len)) {
        return false;
    }
#else
    /* Receive transaction buffer from the master. If this transaction requires it.*/
    if (transaction->initiator2target_buffer_size) {
        if (unlikely(!serial_transport_receive(split_trans_initiator2target_buffer(transaction), transaction->initiator2target_buffer_size))) {
            return false;
        }
    }

    /* Allow any slave processing to occur. */
    if (transaction->slave_callback) {
        transaction->slave_callback(transaction->initiator2target_buffer_size, split_trans_initiator2target_buffer(transaction), transaction->initiator2target_buffer_size, split_trans_target2initiator_buffer(transaction));
    }

    /* Send transaction buffer to the master. If this transaction requires it. */
    if (transaction->target2initiator_buffer_size) {
        if (unlikely(!serial_transport_send(split_trans_target2initiator_buffer(transaction), transaction->target2initiator_buffer_size))) {
            return false;
        }
    }

#endif
    return true;
}

/**
 * @brief Start transaction from the master half to the slave half.
 *
 * @param index Transaction Table index of the transaction to start.
 * @return bool Indicates success of transaction.
 */
bool soft_serial_transaction(int index) {
    /* Clear the receive queue, to start with a clean slate.
     * Parts of failed transactions or spurious bytes could still be in it. */
    serial_transport_driver_clear();

    return initiate_transaction((uint8_t)index);
}

/**
 * @brief Initiate transaction to slave half.
 */
static inline bool initiate_transaction(uint8_t transaction_id) {
    /* Sanity check that we are actually starting a valid transaction. */
    if (unlikely(transaction_id >= NUM_TOTAL_TRANSACTIONS)) {
        serial_dprintf("SPLIT: illegal transaction id\n");
        return false;
    }

    split_shared_memory_lock_autounlock();

    split_transaction_desc_t* transaction = &split_transaction_table[transaction_id];

    /* Send transaction table index to the slave, which doubles as basic handshake token. */
    if (unlikely(!serial_transport_send(&transaction_id, sizeof(transaction_id)))) {
        serial_dprintf("SPLIT: sending handshake failed\n");
        return false;
    }

    uint8_t transaction_id_shake = 0xFF;

    /* Which we always read back first so that we can error out correctly.
     *   - due to the half duplex limitations on return codes, we always have to read *something*.
     *   - without the read, write only transactions *always* succeed, even during the boot process where the slave is not ready.
     */
    if (unlikely(!serial_transport_receive(&transaction_id_shake, sizeof(transaction_id_shake)) || (transaction_id_shake != (transaction_id ^ NUM_TOTAL_TRANSACTIONS)))) {
        serial_dprintf("SPLIT: receiving handshake failed\n");
        return false;
    }

    /* Send transaction buffer to the slave. If this transaction requires it. */
    if (transaction->initiator2target_buffer_size) {
        if (unlikely(!serial_transport_send(split_trans_initiator2target_buffer(transaction), transaction->initiator2target_buffer_size))) {
            serial_dprintf("SPLIT: sending buffer failed\n");
            return false;
        }
    }

    /* Receive transaction buffer from the slave. If this transaction requires it. */
    if (transaction->target2initiator_buffer_size) {
        if (unlikely(!serial_transport_receive(split_trans_target2initiator_buffer(transaction), transaction->target2initiator_buffer_size))) {
            serial_dprintf("SPLIT: receiving buffer failed\n");
            return false;
        }
    }

    return true;
}
