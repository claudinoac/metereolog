#include <stdio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <sdkconfig.h>
#include <driver/gpio.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>
#include <spi.h>
#include <SD.h>
#include <esp_system.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

#include "main.html.hpp"
#include "dht_sensor.hpp"
#include "wifi.hpp"
#include "anemoscope.hpp"
// #include "anemometer.hpp"
#include "pluviometer.hpp"
#include "bmp.hpp"
#include "voltmeter.hpp"
#include "amperimeter.hpp"
#include "lora.hpp"
#include "oled.hpp"
#include "rtc.hpp"
#include "ina219.hpp"
#include "ads1115.hpp"

#define ELEGANTOTA_USE_ASYNC_WEBSERVER 1
#define uS_TO_S_FACTOR 1000000ULL
#define TIME_TO_SLEEP  5
#define TX_CYCLES 5
#define PRG_PIN 0

unsigned long lastSent = 0;


/* ============ WIFI CONFIGS ===================*/ 
const char* ap_ssid = ENV_WIFI_AP_SSID;
const char* ap_pwd = ENV_WIFI_AP_PWD;
const char* ssid = ENV_WIFI_SSID;
const char* password = ENV_WIFI_PASS;

Wifi *wifi_client;

/* ============ OTA CONFIGS ===================*/ 
const char *ota_username = ENV_OTA_USER;
const char *ota_password = ENV_OTA_PASS;

/* ============ CLOCK CONFIGS ===================*/ 
unsigned long epochTime; 

/* ================= LORA CONFIGS ===============*/
#define NSS_LORA   (gpio_num_t)   8
#define DIO1_LORA  (gpio_num_t)   14
#define RESET_LORA (gpio_num_t)   12
#define BUSY_LORA  (gpio_num_t)   13
#define BAND          915.6
#define BANDWIDTH     62.5
#define SPREADING_FACTOR 10
#define CODING_RATE   4/5
#define LORA_POWER    22.0
const char *device_id = ENV_DEVICE_ID;


LoRa *lora;

/* ================= OLED CONFIGS ===============*/

#define OLED_SDA  (gpio_num_t)  17
#define OLED_SCL  (gpio_num_t)  18
#define OLED_RST  (gpio_num_t)  21
#define VEXT_PIN  (gpio_num_t)  36
#define WIDTH  128
#define HEIGHT 64

OLED *display;

/*  ==============  I2C Config ================o */

#define I2C_SDA (gpio_num_t) 41
#define I2C_SCL (gpio_num_t) 42

TwoWire *i2c_channel = new TwoWire(1);

/* ============ SDCARD CONFIGS ===================*/ 

#define SD_SCLK 47 // 48 // SCK
#define SD_MISO 33// 26 // MISO
#define SD_MOSI 48 // 47 // MOSI
#define SD_CS 26 // 33 // CS

SPIClass *sd_spi = nullptr; 

/* ============ SENSOR CONFIGS ===================*/ 
#define ANEMOSCOPE_PIN (gpio_num_t) 4
#define ANEMOMETER_PIN (gpio_num_t) 2
#define DHT_PIN (gpio_num_t) 38
#define PLUVIOMETER_PIN (gpio_num_t) 35
#define SEA_LEVEL_HPA (1013.25)
#define AMPERIMETER_UP_RES 1000
#define AMPERIMETER_LOW_RES 2000

const char *dht_temp_id = ENV_DHT_TEMP_ID;
const char *dht_hum_id = ENV_DHT_HUM_ID;
const char *anemometer_id = ENV_ANEMOMETER_ID;
const char *anemoscope_id = ENV_ANEMOSCOPE_ID;
const char *pluviometer_id = ENV_PLUVIOMETER_ID;
const char *bmp_temp_id = ENV_BMP_TEMP_ID;
const char *bmp_alt_id = ENV_BMP_ALT_ID;
const char *bmp_press_id = ENV_BMP_PRESS_ID;
const char *voltmeter_id = ENV_VOLTMETER_ID;
const char *amperimeter_id = ENV_AMPERIMETER_ID;


DHTSensor *dht_sensor;
DHTInfo dht_reading;

// Anemometer *anemometer;
// AnemometerInfo anemometer_reading;

Anemoscope *anemoscope;
WindDirectionInfo wind_direction_reading;

Pluviometer *pluviometer;
PluviometerInfo pluviometer_reading;

BMPSensor *bmp_sensor;
BMPInfo bmp_reading;

Voltmeter *voltmeter;
VoltmeterInfo voltmeter_reading;

Amperimeter *amperimeter;
AmperimeterInfo amperimeter_reading;

RTC *rtc;

INA219 *power_sensor;
PowerInfo power_info;

ADS1115 *adc_sensor;

/* ============ MISC VARIABLES ===================*/ 

typedef struct __attribute__((packed)) {
    char device_id[33];
    unsigned long timestamp;
    char wind_dir[3];
    float dht_hum;
    float dht_temp;
    float wind_speed;
    float rain_gauge;
    float bmp_temp;
    float bmp_alt;
    float bmp_press;
    float voltage;
    float current;
    float power;
} Packet;

JsonDocument doc;

AsyncWebServer server(80);

char msg_buffer[255]; 

volatile bool data_loop_running = false;
volatile bool is_display_enabled = false;
Packet *current_packet;
hw_timer_t *timer = NULL;
SemaphoreHandle_t global_lock;

/* ============ GLOBAL UTIL METHODS ===================*/ 

String serialize_packet(const Packet *p) {
    String raw_packet = "";
    raw_packet += String(p->device_id) + "|";
    raw_packet += String(p->timestamp) + "|";
    raw_packet += String(p->wind_dir) + "|";
    raw_packet += String(p->dht_hum) + "|";
    raw_packet += String(p->dht_temp) + "|";
    raw_packet += String(p->wind_speed) + "|";
    raw_packet += String(p->rain_gauge) + "|";
    raw_packet += String(p->bmp_temp) + "|";
    raw_packet += String(p->bmp_alt) + "|";
    raw_packet += String(p->bmp_press) + "|";
    raw_packet += String(p->voltage) + "|";
    raw_packet += String(p->current) + "|";
    raw_packet += String(p->power);
    return raw_packet;
}

void pretty_print_packet(const Packet* p) {
  Serial.println("Packet {");
  Serial.print("    device_id = ");   Serial.print(p->device_id);  Serial.println(",");
  Serial.print("    timestamp = ");   Serial.print(p->timestamp);  Serial.println(",");
  Serial.print("    wind_dir = ");    Serial.print(p->wind_dir);   Serial.println(",");
  Serial.print("    dht_hum = ");     Serial.print(p->dht_hum);    Serial.println(",");
  Serial.print("    dht_temp = ");    Serial.print(p->dht_temp);   Serial.println(",");
  Serial.print("    wind_speed = ");  Serial.print(p->wind_speed); Serial.println(",");
  Serial.print("    rain_gauge = ");  Serial.print(p->rain_gauge); Serial.println(",");
  Serial.print("    bmp_temp = ");    Serial.print(p->bmp_temp);   Serial.println(",");
  Serial.print("    bmp_alt = ");     Serial.print(p->bmp_alt);    Serial.println(",");
  Serial.print("    bmp_press = ");   Serial.print(p->bmp_press);  Serial.println(",");
  Serial.print("    voltage = ");     Serial.print(p->voltage);    Serial.println(",");
  Serial.print("    current = ");     Serial.print(p->current);    Serial.println(",");
  Serial.print("    power = ");       Serial.print(p->power);
  Serial.println("}");
}



void onOTAStart() {
    display->display_message("Updating firmware...");
}

void onOTAEnd(bool success) {
    display->display_message("Update finished. \nRebooting...");
}

void onOTAProgress(size_t current, size_t final) {
    // display->display_message("Updating firmware...\nProgress: " + String(float(current) / float(final)));
}

void setup_i2c() {
    pinMode(I2C_SCL, OUTPUT);
    // for (int i = 0; i < 8; i++) {
    //     digitalWrite(I2C_SCL, HIGH);
    //     delayMicroseconds(3);
    //     digitalWrite(I2C_SCL, LOW);
    //     delayMicroseconds(3);
    // }
    // pinMode(I2C_SCL, INPUT_PULLUP);
    // pinMode(I2C_SDA, INPUT_PULLUP);
    if (!i2c_channel->begin(I2C_SDA, I2C_SCL)) {
        Serial.println("Cannot initialize custom bmp I2C Channel");
    };
    i2c_channel->setTimeout(100);
}

void setup_sensors() {
    dht_sensor = new DHTSensor(DHT_PIN, DHT_MODEL_DHT22);
    anemoscope = new Anemoscope(ANEMOSCOPE_PIN);
    // anemometer = new Anemometer(ANEMOMETER_PIN);
    pluviometer = new Pluviometer(PLUVIOMETER_PIN);
    bmp_sensor = new BMPSensor(i2c_channel, SEA_LEVEL_HPA);
    power_sensor = new INA219(i2c_channel);
    adc_sensor = new ADS1115(i2c_channel);
}

void setup_rtc() {
    rtc = new RTC(i2c_channel, wifi_client);
    wifi_client->disable();
}


void setup_sdcard() {
    sd_spi = new SPIClass(HSPI);
    sd_spi->begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    int countdown = 3;
    while (!SD.begin(SD_CS, *sd_spi, 4000000)) {
        Serial.println("Card Mount Failed. Retrying...");
        delay(500);
        countdown -= 1;
        if (countdown < 1) {
            // diagnoseSdFailure();
            throw std::runtime_error("SDCARD not configured.");
        }
    }
    Serial.println("Card Mounted");
    File root = SD.open("/");
    if (root) {
        root.close();
        Serial.println("SD ready.");
    }
}

bool write_line(String filename, String line) {
    File file = SD.open("/" + filename, FILE_APPEND);
    if (file) {
        Serial.println("Writing to file: " + filename);
        file.println(line);
        file.close();
        Serial.println("Written to file!");
        return true;
    }
    Serial.println("Cannot open file: " + filename);
    return false;
}

void setup_network() {
    lora = new LoRa(NSS_LORA, DIO1_LORA, RESET_LORA, BUSY_LORA, BAND, BANDWIDTH, SPREADING_FACTOR, CODING_RATE, LORA_POWER, Receptor);
    wifi_client = new Wifi((char *)ssid, (char *)password/*, (char *)ap_ssid, (char *)ap_pwd*/);
    lora->begin();
}

void setup_display() {
    display = new OLED(OLED_SDA, OLED_SCL, OLED_RST, VEXT_PIN, WIDTH, HEIGHT);
    display->begin();
}

void setup_webserver() {
  server.on("/stats", HTTP_GET, [](AsyncWebServerRequest *request) {
    JsonDocument stats_doc;
    stats_doc["timestamp"] = doc[dht_temp_id]["timestamp"];

    stats_doc["anemometer"] = doc[anemometer_id]["value"] ? doc[anemometer_id]["value"] : 0;
    stats_doc["wind_dir"] = doc[anemoscope_id]["value"];
    stats_doc["voltmeter"] = doc[voltmeter_id]["value"];
    stats_doc["amperimeter"] = doc[amperimeter_id]["value"];

    JsonObject bmp = stats_doc["bmp"].to<JsonObject>();
    bmp["temperature"] = doc[bmp_temp_id]["value"];
    bmp["pressure"] = doc[bmp_press_id]["value"];
    bmp["altitude"] = doc[bmp_alt_id]["value"];

    JsonObject dht_11 = stats_doc["dht_11"].to<JsonObject>();
    dht_11["temperature"] = doc[dht_temp_id]["value"];
    dht_11["humidity"] = doc[dht_hum_id]["value"];
    
    String stats_output;
    serializeJson(stats_doc, stats_output);
    request->send(200, "application/json", stats_output);
  });

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/html", index_html);
  });
 
  ElegantOTA.begin(&server);
  ElegantOTA.setAuth(ota_username, ota_password);
  ElegantOTA.onStart(onOTAStart);
  ElegantOTA.onProgress(onOTAProgress);
  ElegantOTA.onEnd(onOTAEnd);
  server.begin();
  Serial.println("HTTP server started");
}

void loop_webserver() {
  ElegantOTA.loop();
}

void read_sensors() {
    time_t current_time = rtc->get_time();
    dht_reading = dht_sensor->read();
    wind_direction_reading = anemoscope->read();
    bmp_reading = bmp_sensor->read();
    pluviometer_reading = pluviometer->read();
    power_info = power_sensor->read();
    // anemometer_reading = anemometer->read();
    
    if (current_packet == NULL) {
        current_packet = (Packet *)malloc(sizeof(Packet));
        current_packet->wind_speed = 0; // anemometer_reading.wind_speed;
        strcpy(current_packet->wind_dir, wind_direction_reading.direction);
        current_packet->dht_temp = (dht_reading.temperature);
        current_packet->dht_hum = dht_reading.humidity; 
        current_packet->rain_gauge = pluviometer_reading.collected_rain_mm;
        current_packet->bmp_temp = bmp_reading.temperature;
        current_packet->bmp_alt = bmp_reading.altitude;
        current_packet->bmp_press = bmp_reading.pressure;
        current_packet->voltage = power_info.voltage;
        current_packet->current = power_info.current;
        current_packet->power = power_info.power;
    } else {
        current_packet->dht_temp = (current_packet->dht_temp + dht_reading.temperature) / 2;
        current_packet->dht_hum = (current_packet->dht_hum + dht_reading.humidity) / 2; 
        current_packet->bmp_temp = (current_packet->bmp_temp + bmp_reading.temperature) / 2;
        current_packet->bmp_alt = (current_packet->bmp_alt + bmp_reading.altitude) / 2;
        current_packet->bmp_press = (current_packet->bmp_press + bmp_reading.pressure) / 2;
        current_packet->voltage = (current_packet->voltage + power_info.voltage) / 2;
        current_packet->current = (current_packet->current + power_info.current) / 2;
        current_packet->power = (current_packet->power + power_info.power) / 2;
    }
    current_packet->rain_gauge = pluviometer_reading.collected_rain_mm;
    current_packet->timestamp = current_time;
    strcpy(current_packet->device_id, device_id);
}

void IRAM_ATTR turn_off_display() {
    is_display_enabled = false;
}

void IRAM_ATTR run_display() {
    is_display_enabled = true;
}

void data_loop(void *pvParameters) {
    while(true) {
        int lora_error_count = 0;
        String raw_packet = "";
        if (xSemaphoreTake(global_lock, portMAX_DELAY) == pdTRUE) {
            read_sensors();
            raw_packet = serialize_packet(current_packet);
            // pretty_print_packet(current_packet);
            xSemaphoreGive(global_lock);
        }
        if (!raw_packet.isEmpty() && (millis() - lastSent) > TIME_TO_SLEEP * 60000 ) {
            write_line("aru_0_data.txt", raw_packet);
            if (lora->send_message(raw_packet)) {
                lora_error_count = 0;
            } else {
                if (lora_error_count >= 3) {
                    esp_restart();
                } else {
                    lora_error_count += 1;
                }
            };
            pluviometer->reset_counter();
            lastSent = millis();
        }
        delay(1000);
    }
}
void setup(){
    global_lock = xSemaphoreCreateMutex();
    Serial.begin(115200);
    Serial.println("Metereolog Weather Station ARU 01 Starting...");
    setup_display();
    display->display_message("Metereolog Weather Station\nARU 01 Starting...");
    try {
        setup_i2c();
        setup_network();
        setup_rtc();
        setup_sensors();
    } catch (const std::runtime_error& error) {
        display->display_message(error.what());
        esp_restart();
    }
    setup_sdcard();
    // pinMode(PRG_PIN, INPUT_PULLUP);
    // attachInterrupt(digitalPinToInterrupt(PRG_PIN), run_display, FALLING);
    // setup_webserver();
    display->display_message("Configured!");
    // timer = timerBegin(0, 80, true);
    // timerAttachInterrupt(timer, &turn_off_display, true);
    // timerAlarmWrite(timer, 5000000, true);
    // timerAlarmEnable(timer);

    // loop();
    // esp_sleep_enable_timer_wakeup(TIME_TO_SLEEP * 60ULL * uS_TO_S_FACTOR);
    // esp_deep_sleep_start();
    xTaskCreatePinnedToCore(
      data_loop,   /* Task function */
      "Data Loop", /* Name for debugging */
      4096,           /* Stack depth in bytes */
      NULL,           /* Pass input parameters */
      1,              /* Task priority */
      NULL,           /* Task handle */
      1               /* Core ID (0 or 1) */
    );
};


void loop() {
    // if (!is_display_enabled) {
        // display->disable();
    // } else {
        if (xSemaphoreTake(global_lock, portMAX_DELAY) == pdTRUE) {
            if (current_packet != NULL) {
                float adc_voltage = adc_sensor->read_channel(0);
                display->display_message(
                    "Time: " + rtc->get_time_formatted()
                    + "\nT: " + String(current_packet->bmp_temp) + " " + String(current_packet->dht_temp)
                    + "\nH: " + String(current_packet->dht_hum)
                    + " P: " + String(current_packet->bmp_press)
                    + "\nV: " + String(current_packet->voltage)
                    + " A: " + String(current_packet->current)
                    + "\nR: " + String(current_packet->rain_gauge, 1) + " mm " + "D: " + current_packet->wind_dir 
                );
                // timerAlarmWrite(timer, 5000000, true);
                // timerAlarmEnable(timer);
            }
            xSemaphoreGive(global_lock);
        }
    // }
    delay(500);
}

