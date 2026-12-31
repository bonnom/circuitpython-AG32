// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "supervisor/internal_flash.h"

#include <string.h>

#include "peripherals/ag32.h"
#include "peripherals/ag32_clocks.h"
#include "supervisor/flash.h"
#include "supervisor/shared/safe_mode.h"

#define SECTOR_SIZE     (4096u)
#define NO_SECTOR       (0xffffffffu)

#define CR_LOCK         (0x80u)
#define CR_SECTOR_ERASE (0x42u)
#define CR_PROGRAM      (0x0001u)
#define CR_STREAM       (0x8000u)   // take words one after another, without polling BUSY
#define CR_READ         (0x4000u)
#define CR_START        (0x0040u)

// SPI NOR "read unique ID": opcode, data byte count and dummy byte count.
#define READ_UNIQUE_ID(count) (0x4bu | (count) << 8 | 4u << 16)

// Longest the controller may stay busy before the write counts as failed.
#define TIMEOUT_MS      (1000)

// Holds the sector being modified, because erasing works on whole sectors.
static uint32_t cache[SECTOR_SIZE / sizeof(uint32_t)];
static uint32_t cached_sector = NO_SECTOR;
static bool cache_dirty;

static inline __attribute__((always_inline)) bool wait_idle(uint64_t timeout) {
    uint64_t deadline = ag32_mtime() + timeout;
    while (FLASH_SR & FLASH_SR_BUSY) {
        if (ag32_mtime() > deadline) {
            return false;
        }
    }
    return true;
}

static inline __attribute__((always_inline)) void unlock(void) {
    FLASH_KEYR = 0x45670123;
    FLASH_KEYR = 0xcdef89ab;
}

// Everything between unlock and lock runs from SRAM with interrupts off, since
// flash can't be read while it is being changed.
static AG32_RAMFUNC bool rewrite_sector(uint32_t sector, const uint32_t *data, uint64_t timeout) {
    volatile uint32_t *flash = (volatile uint32_t *)sector;
    uint32_t mstatus;
    __asm volatile ("csrrci %0, mstatus, 8" : "=r" (mstatus));

    unlock();
    FLASH_AR = sector;
    FLASH_CR = CR_SECTOR_ERASE;
    bool ok = wait_idle(timeout);
    FLASH_CR = CR_LOCK;

    if (ok) {
        unlock();
        FLASH_CR = CR_PROGRAM | CR_STREAM;
        for (uint32_t i = 0; i < SECTOR_SIZE / sizeof(uint32_t); i++) {
            flash[i] = data[i];
        }
        FLASH_CR = CR_PROGRAM;
        ok = wait_idle(timeout);
        FLASH_CR = CR_LOCK;
    }

    __asm volatile ("csrs mstatus, %0" : : "r" (mstatus & 8));
    return ok;
}

// The controller only keeps the last four bytes it read, so longer reads end with the
// word that is wanted.
AG32_RAMFUNC void internal_flash_unique_id(uint32_t id[4]) {
    uint32_t mstatus;
    __asm volatile ("csrrci %0, mstatus, 8" : "=r" (mstatus));
    unlock();
    for (uint32_t i = 0; i < 4; i++) {
        FLASH_READ_CTRL = READ_UNIQUE_ID(4 * (i + 1));
        FLASH_CR = CR_READ;
        // Let earlier flash accesses finish before starting.
        uint64_t start = ag32_mtime() + 4096;
        while (ag32_mtime() < start) {
        }
        FLASH_CR = CR_READ | CR_START;
        id[i] = wait_idle(100000) ? FLASH_READ_DATA : 0;
    }
    FLASH_CR = CR_LOCK;
    __asm volatile ("csrs mstatus, %0" : : "r" (mstatus & 8));
}

void supervisor_flash_init(void) {
}

uint32_t supervisor_flash_get_block_size(void) {
    return FILESYSTEM_BLOCK_SIZE;
}

uint32_t supervisor_flash_get_block_count(void) {
    return INTERNAL_FLASH_FILESYSTEM_NUM_BLOCKS;
}

void port_internal_flash_flush(void) {
    if (!cache_dirty) {
        return;
    }
    cache_dirty = false;
    if (memcmp(cache, (const void *)cached_sector, SECTOR_SIZE) == 0) {
        return;
    }
    uint64_t timeout = (uint64_t)ag32_mtime_hz() * TIMEOUT_MS / 1000;
    // The controller reports no useful errors, so trust only what reads back.
    if (!rewrite_sector(cached_sector, cache, timeout) ||
        memcmp(cache, (const void *)cached_sector, SECTOR_SIZE) != 0) {
        reset_into_safe_mode(SAFE_MODE_FLASH_WRITE_FAIL);
    }
}

void supervisor_flash_release_cache(void) {
    supervisor_flash_flush();
    cached_sector = NO_SECTOR;
}

static bool blocks_valid(uint32_t block, uint32_t num_blocks) {
    return block < INTERNAL_FLASH_FILESYSTEM_NUM_BLOCKS &&
           num_blocks <= INTERNAL_FLASH_FILESYSTEM_NUM_BLOCKS - block;
}

mp_uint_t supervisor_flash_read_blocks(uint8_t *dest, uint32_t block, uint32_t num_blocks) {
    if (!blocks_valid(block, num_blocks)) {
        return 1;
    }
    for (uint32_t i = 0; i < num_blocks; i++) {
        uint32_t address = INTERNAL_FLASH_FILESYSTEM_START_ADDR + (block + i) * FILESYSTEM_BLOCK_SIZE;
        uint32_t sector = address & ~(SECTOR_SIZE - 1);
        const uint8_t *src = (const uint8_t *)address;
        if (sector == cached_sector) {
            src = (const uint8_t *)cache + (address - sector);
        }
        memcpy(dest + i * FILESYSTEM_BLOCK_SIZE, src, FILESYSTEM_BLOCK_SIZE);
    }
    return 0;
}

mp_uint_t supervisor_flash_write_blocks(const uint8_t *src, uint32_t block, uint32_t num_blocks) {
    if (!blocks_valid(block, num_blocks)) {
        return 1;
    }
    for (uint32_t i = 0; i < num_blocks; i++) {
        uint32_t address = INTERNAL_FLASH_FILESYSTEM_START_ADDR + (block + i) * FILESYSTEM_BLOCK_SIZE;
        uint32_t sector = address & ~(SECTOR_SIZE - 1);
        if (sector != cached_sector) {
            port_internal_flash_flush();
            memcpy(cache, (const void *)sector, SECTOR_SIZE);
            cached_sector = sector;
        }
        memcpy((uint8_t *)cache + (address - sector), src + i * FILESYSTEM_BLOCK_SIZE, FILESYSTEM_BLOCK_SIZE);
        cache_dirty = true;
    }
    return 0;
}
