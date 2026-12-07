/*
 * =====================================================================================
 *
 *       Filename:  wifi.hpp
 *
 *    Description: Wrapper library for wifi connection
 *
 *        Version:  1.0
 *        Created:  22/04/2025 04:20:20
 *       Revision:  none
 *       Compiler:  clang
 *
 *         Author:  Alisson Claudino
 *   Organization:  UFSC
 *
 * =====================================================================================
 */

#ifndef WIFI_H
#define WIFI_H

#include <WiFi.h>
#include <WiFiClientSecure.h>


class Wifi {
    WiFiClientSecure *client;
    char *ssid;
    char *password;

    public:
        Wifi(char *ssid, char *password);
        Wifi(char *ssid, char* password, char *ap_ssid, char *ap_pwd);
        WiFiClientSecure *getClient();
        bool status; // true for connected, false for not connected
        bool disable();
};

#endif
