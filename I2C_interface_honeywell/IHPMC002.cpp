#include "IHPMC002.h"

// Datasheet: I2C osoite 0x08 (7-bit), write = 0x10, read = 0x11
// Start measurement: S 0x10 0x00 0x10 0x05 0x00 0xF6 P
// Stop measurement : S 0x10 0x01 0x04 P
// Read data        : S 0x10 0x03 0x00 P, S 0x11 [30 bytes] P
// Jokainen kenttä  : hi, lo, crc (CRC8, init 0xFF, poly 0x31)

IHPMC002::IHPMC002(TwoWire& wire, uint8_t address)
    : _wire(wire), _addr(address) {}

//--------------------------------------------------------------------
// Public
//--------------------------------------------------------------------

bool IHPMC002::begin() {
    _initialized = true;
    _lastError = 0;
    return true;
}

bool IHPMC002::start() {
    if (!_initialized) {
        _lastError = -1; // ei kutsuttu begin()
        return false;
    }

    if (!wakeBus()) {
        // _lastError asetettu wakeBus():ssa
        return false;
    }

    if (!sendStartCommand()) {
        // _lastError asetettu sendStartCommand():ssa
        return false;
    }

    // Anturille hetki aikaa mennä measurement modeen
    delay(1000);
    return true;
}

bool IHPMC002::stop() {
    if (!_initialized) {
        _lastError = -1;
        return false;
    }
    if (!sendStopCommand()) {
        return false;
    }
    return true;
}

bool IHPMC002::read(IHPMC002_Measurement& out) {
    if (!_initialized) {
        _lastError = -1;
        return false;
    }

    const size_t len = 30;
    uint8_t buf[len];

    if (!readRaw(buf, len)) {
        return false;
    }

    // Parsitaan 4 kenttää: PM1.0, PM2.5, PM4.0, PM10
    // Byte 0..2  : PM1.0
    // Byte 3..5  : PM2.5
    // Byte 6..8  : PM4.0
    // Byte 9..11 : PM10
    uint16_t pm1_mg   = 0;
    uint16_t pm25_mg  = 0;
    uint16_t pm4_mg   = 0;
    uint16_t pm10_mg  = 0;

    bool ok = true;
    ok &= parseField(buf,  0, pm1_mg);
    ok &= parseField(buf,  3, pm25_mg);
    ok &= parseField(buf,  6, pm4_mg);
    ok &= parseField(buf,  9, pm10_mg);

    if (!ok) {
        _lastError = -3; // CRC-virhe
        return false;
    }

    // Datasheet: yksikkö mg/m³ → muutetaan µg/m³ kertomalla 1000:lla
    out.pm1_0 = static_cast<float>(pm1_mg)  * 1000.0f;
    out.pm2_5 = static_cast<float>(pm25_mg) * 1000.0f;
    out.pm4_0 = static_cast<float>(pm4_mg)  * 1000.0f;
    out.pm10  = static_cast<float>(pm10_mg) * 1000.0f;

    _lastError = 0;
    return true;
}

//--------------------------------------------------------------------
// Private helpers
//--------------------------------------------------------------------

// CRC8 (init 0xFF, poly 0x31) – suoraan datasheetin pseudokoodista
uint8_t IHPMC002::crc8(const uint8_t* data, uint8_t len) {
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; ++b) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x31;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

bool IHPMC002::parseField(const uint8_t* buf, size_t offset, uint16_t& value) {
    uint8_t hi   = buf[offset + 0];
    uint8_t lo   = buf[offset + 1];
    uint8_t crcS = buf[offset + 2];

    uint8_t tmp[2] = { hi, lo };
    uint8_t crcC   = crc8(tmp, 2);

    if (crcC != crcS) {
        return false;
    }

    value = (static_cast<uint16_t>(hi) << 8) | lo;
    return true;
}

// I2C-bussin herätys: lähetetään 0xFF (low-pulssi SDA-linjalle)
bool IHPMC002::wakeBus() {
    _wire.beginTransmission(_addr);
    _wire.write(0xFF);
    uint8_t err = _wire.endTransmission();
    if (err != 0) {
        _lastError = err;
        return false;
    }
    delay(10); // datasheet: vähintään 10 ms aktivoinnin jälkeen
    return true;
}

bool IHPMC002::sendStartCommand() {
    _wire.beginTransmission(_addr);
    // Datasheet 3.3.1: Start measurement data: 0x00 0x10 0x05 0x00 0xF6
    _wire.write(0x00);
    _wire.write(0x10);
    _wire.write(0x05);
    _wire.write(0x00);
    _wire.write(0xF6);
    uint8_t err = _wire.endTransmission();
    if (err != 0) {
        _lastError = err;
        return false;
    }
    return true;
}

bool IHPMC002::sendStopCommand() {
    _wire.beginTransmission(_addr);
    // Datasheet 3.3.2: Stop measurement data: 0x01 0x04
    _wire.write(0x01);
    _wire.write(0x04);
    uint8_t err = _wire.endTransmission();
    if (err != 0) {
        _lastError = err;
        return false;
    }
    return true;
}

bool IHPMC002::readRaw(uint8_t* buf, size_t len) {
    if (len < 30) {
        _lastError = -2; // liian pieni bufferi
        return false;
    }

    // Lähetetään read data -komento
    _wire.beginTransmission(_addr);
    // Datasheet 3.3.3: Read data command bytes: 0x03 0x00
    _wire.write(0x03);
    _wire.write(0x00);
    uint8_t err = _wire.endTransmission();
    if (err != 0) {
        _lastError = err;
        return false;
    }

    // Pyydetään 30 tavua
    int requested = 30;
    int n = _wire.requestFrom(static_cast<int>(_addr), requested);
    if (n != requested) {
        _lastError = -4; // väärä määrä tavuja
        return false;
    }

    for (int i = 0; i < requested && _wire.available(); ++i) {
        buf[i] = _wire.read();
    }

    return true;
}
