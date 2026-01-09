#pragma once
#ifndef IHPMC002_H
#define IHPMC002_H

#include <Arduino.h>
#include <Wire.h>

struct IHPMC002_Measurement {
    // Yksikkö: µg/m³
    float pm1_0;
    float pm2_5;
    float pm4_0;
    float pm10;
};

class IHPMC002 {
public:
    /**
     * @brief Konstruktorissa annetaan I2C-väylä ja osoite
     * @param wire viittaus TwoWire-olioon (esim. Wire)
     * @param address I2C-osoite (datasheetin mukaan 0x08)
     */
    IHPMC002(TwoWire& wire, uint8_t address = 0x08);

    /**
     * @brief begin() ei pakosta tee muuta kuin merkkaa olion käyttövalmiiksi.
     *        Oletus: Wire.begin(SDA, SCL) on kutsuttu aiemmin setup():ssa.
     * @return true, jos olio alustettu
     */
    bool begin();

    /**
     * @brief Käynnistää mittaustilan (Start measurement -komento)
     * @return true, jos komento onnistui I2C-tasolla
     */
    bool start();

    /**
     * @brief Pysäyttää mittauksen (Stop measurement -komento)
     * @return true, jos komento onnistui I2C-tasolla
     */
    bool stop();

    /**
     * @brief Lukee yhden mittausrivin anturilta.
     * @param out täytettävä mittausrakenne (µg/m³)
     * @return true, jos luku + CRC-tarkistus onnistuivat
     */
    bool read(IHPMC002_Measurement& out);

    /**
     * @brief Palauttaa viimeisimmän virhekoodin
     *        0 = OK, muu = I2C-virhekoodi tai oma virhekoodi
     */
    int lastError() const { return _lastError; }

private:
    TwoWire& _wire;
    uint8_t  _addr;
    bool     _initialized = false;
    int      _lastError   = 0;

    // Datalehden CRC8 (init 0xFF, poly 0x31)
    static uint8_t crc8(const uint8_t* data, uint8_t len);

    // Parsii yhden kentän (3 tavua: hi, lo, crc) offsetista
    static bool parseField(const uint8_t* buf, size_t offset, uint16_t& value);

    // Lähettää datasheetin mukaisen "bus activation" -pulsin (0xFF) SDA-linjalle
    bool wakeBus();

    // Lähettää start measurement -komennon
    bool sendStartCommand();

    // Lähettää stop measurement -komennon
    bool sendStopCommand();

    // Lähettää read data -komennon ja lukee 30 tavua bufferiin
    bool readRaw(uint8_t* buf, size_t len);
};

#endif // IHPMC002_H
