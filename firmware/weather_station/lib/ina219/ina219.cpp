/*
 * =====================================================================================
 *
 *       Filename:  ina219.cpp
 *
 *    Description: 
 *
 *
 *        Version:  1.0
 *        Created:  23/09/2026 14:47:32
 *       Revision:  none
 *       Compiler:  gcc
 *
 *         Author:  YOUR NAME (), 
 *   Organization:  
 *
 * =====================================================================================
 */
#include "ina219.hpp"
#include <stdexcept>

INA219::INA219(TwoWire *i2c_channel) {
    this->sensor = new Adafruit_INA219();
    unsigned status = this->sensor->begin(i2c_channel);
    int countdown = 10;
    while(!status) {
        Serial.println(F("Could not find a valid INA219 sensor, check wiring or try a different address!"));
        status = this->sensor->begin(i2c_channel);
        delay(2000);
        countdown -= 1;
        if (countdown < 1) {
            throw std::runtime_error("INA219 not configured.");
        }
    }
    this->sensor->setCalibration_16V_400mA();

    // Enables 128-bit sampling
    uint16_t config = INA219_CONFIG_BVOLTAGERANGE_16V |        // Changed from 32V
                      INA219_CONFIG_GAIN_1_40MV |              // Changed from GAIN_8_320MV
                      INA219_CONFIG_BADCRES_12BIT_128S_69MS |
                      INA219_CONFIG_SADCRES_12BIT_128S_69MS |
                      INA219_CONFIG_MODE_SANDBVOLT_CONTINUOUS;

    i2c_channel->beginTransmission(0x40); // Ensure this matches your sensor's address if not 0x40
    i2c_channel->write(INA219_REG_CONFIG);          // 0x00
    i2c_channel->write((config >> 8) & 0xFF);
    i2c_channel->write(config & 0xFF);
    i2c_channel->endTransmission();
    Serial.println("INA219 initialized successfully!");

}

PowerInfo INA219::read() {
    delay(150);
    float shuntVoltage_mV = this->sensor->getShuntVoltage_mV();
    float voltage = this->sensor->getBusVoltage_V() + (this->sensor->getShuntVoltage_mV() * 0.001) + this->offset;
    float current = this->sensor->getCurrent_mA();
    float power = voltage * current;

    return PowerInfo { voltage, current, power };
}

