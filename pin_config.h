/*
 * @Description: ESP32-S3-CAN-2CH pin map
 * @Author: LILYGO_L / Waveshare ESP32-S3-CAN-2CH
 * @Date: 2023-06-05 13:01:59
 * @LastEditTime: 2026-11-27
 */
#pragma once

// Waveshare ESP32-S3-CAN-2CH.
// CAN_1 screw terminal: ESP32-S3 TWAI. This firmware calls it CAN B.
// CAN_2 screw terminal: XL2515QF20 (MCP2515 compatible, 16 MHz). This firmware calls it CAN A.
// The XL2515 reset pin is not wired to a GPIO. Init uses the SPI reset command.

#define CAN_TX 15
#define CAN_RX 16

#define SPI_SCLK 21
#define SPI_MOSI 41
#define SPI_MISO 42

#define MCP2515_CS 17
#define MCP2515_INT 18
#define MCP2515_SCLK SPI_SCLK
#define MCP2515_MOSI SPI_MOSI
#define MCP2515_MISO SPI_MISO
#define MCP2515_RST (-1)
