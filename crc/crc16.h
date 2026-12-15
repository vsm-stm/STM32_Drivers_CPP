#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief CRC-16/MODBUS over len bytes, excluding the CRC field.
 * @note Define crc16_modbus_runtime when compiling crc16.c to use bitwise
 *       calculation instead of the default 512-byte lookup table.
 * @param data Readable buffer. May be null for an empty input.
 * @param len Byte count.
 * @return Numeric CRC, 0xFFFF for empty input and 0x4B37 for "123456789".
 * Send the low byte first on Modbus RTU.
 */
uint16_t crc16_modbus(const void *data, size_t len);

#ifdef __cplusplus
}
#endif
