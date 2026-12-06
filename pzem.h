#pragma once
#include <Arduino.h>

// PZEM-004T v3.0 Modbus-RTU 驱动（不依赖第三方 Modbus 库）
// 功能码 0x04 读输入寄存器 0x0000~0x0009，共 10 个寄存器

struct PzemData {
  float voltage   = 0;   // V
  float current   = 0;   // A
  float power     = 0;   // W
  float energy    = 0;   // kWh（表内累计值）
  float frequency = 0;   // Hz
  float pf        = 0;   // 0~1
  bool  alarm     = false;
  bool  valid     = false;
  uint32_t ok  = 0;
  uint32_t err = 0;
};

class Pzem004T {
 public:
  void begin(HardwareSerial &port, int8_t rxPin, int8_t txPin, uint8_t addr) {
    _port = &port;
    _addr = addr;
    _port->begin(9600, SERIAL_8N1, rxPin, txPin);
    _port->setTimeout(300);
  }

  bool read(PzemData &d) {
    uint8_t req[8] = {_addr, 0x04, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x00};
    uint8_t buf[32];
    if (!transact(req, 8, buf, 25) || buf[1] != 0x04 || buf[2] != 20) {
      d.valid = false;
      d.err++;
      return false;
    }
    uint16_t r[10];
    for (int i = 0; i < 10; i++) r[i] = ((uint16_t)buf[3 + i * 2] << 8) | buf[4 + i * 2];

    d.voltage   = r[0] / 10.0f;
    d.current   = (((uint32_t)r[2] << 16) | r[1]) / 1000.0f;
    d.power     = (((uint32_t)r[4] << 16) | r[3]) / 10.0f;
    d.energy    = (((uint32_t)r[6] << 16) | r[5]) / 1000.0f;   // Wh -> kWh
    d.frequency = r[7] / 10.0f;
    d.pf        = r[8] / 100.0f;
    d.alarm     = (r[9] != 0x0000);
    d.valid     = true;
    d.ok++;
    return true;
  }

  // 清零表内累计电量（谨慎使用，固件侧的历史不会因此清除）
  bool resetEnergy() {
    uint8_t req[8] = {_addr, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    uint8_t buf[16];
    return transact(req, 8, buf, 8);
  }

  // 修改从站地址，改完请同步改 config.h 的 PZEM_ADDR
  bool setAddress(uint8_t newAddr) {
    uint8_t req[8] = {_addr, 0x06, 0x00, 0x02, 0x00, newAddr, 0x00, 0x00};
    uint8_t buf[16];
    if (transact(req, 8, buf, 8)) {
      _addr = newAddr;
      return true;
    }
    return false;
  }

  uint8_t address() const { return _addr; }

 private:
  HardwareSerial *_port = nullptr;
  uint8_t _addr = 0x01;

  static uint16_t crc16(const uint8_t *p, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
      c ^= p[i];
      for (int j = 0; j < 8; j++) c = (c & 1) ? (c >> 1) ^ 0xA001 : (c >> 1);
    }
    return c;
  }

  bool transact(uint8_t *req, size_t reqLen, uint8_t *resp, size_t respLen) {
    uint16_t c = crc16(req, reqLen - 2);
    req[reqLen - 2] = c & 0xFF;
    req[reqLen - 1] = c >> 8;

    while (_port->available()) _port->read();
    _port->write(req, reqLen);
    _port->flush();

    size_t got = 0;
    uint32_t t0 = millis();
    while (got < respLen && millis() - t0 < 400) {
      if (_port->available()) resp[got++] = _port->read();
    }
    if (got < respLen) return false;

    uint16_t want = crc16(resp, respLen - 2);
    uint16_t have = (uint16_t)resp[respLen - 2] | ((uint16_t)resp[respLen - 1] << 8);
    return want == have;
  }
};
