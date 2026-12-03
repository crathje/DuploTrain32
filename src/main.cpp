#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#if defined(ESP32)
#include <WiFiMulti.h>
WiFiMulti wifiMulti;
#elif defined(ESP8266)
#include <ESP8266WiFiMulti.h>
ESP8266WiFiMulti wifiMulti;
#endif
#include <ESPAsyncWiFiManager.h>
#include <ElegantOTA.h>

#ifdef ARDUINO_ESP32C3_DEV
#ifndef DEFAULT_PIN_POTI
#define DEFAULT_PIN_POTI GPIO_NUM_0
#endif
#ifndef DEFAULT_PIN_BUTTON_BREAK
#define DEFAULT_PIN_BUTTON_BREAK GPIO_NUM_1
#endif
#ifndef DEFAULT_PIN_BUTTON_HONK
#define DEFAULT_PIN_BUTTON_HONK GPIO_NUM_2
#endif
#ifndef DEFAULT_PIN_BUTTON_WATER
#define DEFAULT_PIN_BUTTON_WATER GPIO_NUM_3
#endif
#ifndef DEFAULT_PIN_BUTTON_STEAM_WHISTLE
#define DEFAULT_PIN_BUTTON_STEAM_WHISTLE GPIO_NUM_4
#endif
#ifndef DEFAULT_PIN_BUTTON_CROSSING_WHISTLE
#define DEFAULT_PIN_BUTTON_CROSSING_WHISTLE GPIO_NUM_5
#endif
#ifndef DEFAULT_PIN_BUTTON_LIGHT
#define DEFAULT_PIN_BUTTON_LIGHT GPIO_NUM_6
#endif
#ifndef DEFAULT_PIN_LED
#define DEFAULT_PIN_LED GPIO_NUM_7
#endif
#endif

#ifdef ARDUINO_ESP32_DEV
#ifndef DEFAULT_PIN_POTI
#define DEFAULT_PIN_POTI GPIO_NUM_35
#endif
#ifndef DEFAULT_PIN_BUTTON_BREAK
#define DEFAULT_PIN_BUTTON_BREAK GPIO_NUM_32
#endif
#ifndef DEFAULT_PIN_BUTTON_HONK
#define DEFAULT_PIN_BUTTON_HONK GPIO_NUM_33
#endif
#ifndef DEFAULT_PIN_BUTTON_WATER
#define DEFAULT_PIN_BUTTON_WATER GPIO_NUM_25
#endif
#ifndef DEFAULT_PIN_BUTTON_STEAM_WHISTLE
#define DEFAULT_PIN_BUTTON_STEAM_WHISTLE GPIO_NUM_26
#endif
#ifndef DEFAULT_PIN_BUTTON_CROSSING_WHISTLE
#define DEFAULT_PIN_BUTTON_CROSSING_WHISTLE GPIO_NUM_27
#endif
#ifndef DEFAULT_PIN_BUTTON_LIGHT
#define DEFAULT_PIN_BUTTON_LIGHT GPIO_NUM_14
#endif
#ifndef DEFAULT_PIN_LED
#define DEFAULT_PIN_LED GPIO_NUM_13
#endif
#endif

enum dpl_sounds : int
{
  SOUND_BREAK = 3,
  SOUND_HONKY = 5,
  SOUND_WATERFILL = 7,
  SOUND_STEAM_WHISTLE = 9,
  SOUND_CROSSING_WHISTLE = 10,
};

enum dpl_color : int
{
  COLOR_BLACK = 0,
  COLOR_PINK = 1,
  COLOR_PURPLE = 2,
  COLOR_BLUE = 3,
  COLOR_LIGHT_BLUE = 4,
  COLOR_CYAN = 5,
  COLOR_GREEN = 6,
  COLOR_YELLOW = 7,
  COLOR_ORANGE = 8,
  COLOR_RED = 9,
  COLOR_WHITE = 10,
  COLOR_NONE = 255
};

struct dpl_state
{
  int currentColor = COLOR_BLACK;
  uint32_t poti_raw = 0;
  int direction = 0;
};
typedef struct dpl_state dpl_state;
dpl_state _state;

struct dpl_config
{
  gpio_num_t pin_poti = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_BREAK = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_HONK = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_WATER = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_STEAM_WHISTLE = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_CROSSING_WHISTLE = GPIO_NUM_NC;
  gpio_num_t PIN_BUTTON_LIGHT = GPIO_NUM_NC;
  int milliVoltMin = 950;
  int milliVoltMax = 2200;
};
typedef struct dpl_config dpl_config;
dpl_config _config;

const char builddate[28] = __DATE__ " " __TIME__;

// https://www.instructables.com/Wooden-Bluetooth-Remote-for-Lego-Duplo-Train/
// https://docs.pybricks.com/projects/pybricksdev/en/latest/api/ble/lwp3/index.html

BLEUUID serviceUUID("00001623-1212-efde-1623-785feabcd123");
// The characteristic of the remote service we are interested in.
BLEUUID charUUID("00001624-1212-efde-1623-785feabcd123");
static uint8_t prepval[] = {0x0a, 0x00, 0x41, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x01};
BLERemoteCharacteristic *rc;

AsyncWebServer webServer(80);
DNSServer dns;
bool wifiEnabled = false;

BLEScan *pBLEScan;
BLEClient *pClient;
enum R_STATE
{
  INIT,
  SCANNING,
  CONNECT,
  POLL
};
R_STATE runState = INIT;
boolean connected = false;
BLEAdvertisedDevice *myDevice;
volatile unsigned long ble_command_sent = 0;

unsigned long ble_scan_started = 0;
void initiate_ble_scan()
{
  runState = SCANNING;
  ble_scan_started = millis();
  pBLEScan->setActiveScan(true);
  pBLEScan->start(5, false);
}

class MyClientCallback : public BLEClientCallbacks
{
  void onConnect(BLEClient *pclient)
  {
  }

  void onDisconnect(BLEClient *pclient)
  {
    Serial.println("onDisconnect");
    connected = false;
    initiate_ble_scan();
  }
};

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks
{
  void onResult(BLEAdvertisedDevice advertisedDevice)
  {
    char desiredDevicePrefix[] = "Train";
    if (advertisedDevice.haveName() && strncmp(advertisedDevice.getName().c_str(), desiredDevicePrefix, strlen(desiredDevicePrefix)) == 0)

    {
      Serial.printf("Found matching device: %s\r\n", advertisedDevice.getName().c_str());
      BLEDevice::getScan()->stop();
      myDevice = new BLEAdvertisedDevice(advertisedDevice);
      runState = CONNECT;
    }
    else
    {
      Serial.printf("Found some other device: %s\r\n", advertisedDevice.getName().c_str());
    }
  }
};

bool connectToServer()
{
  Serial.print("Forming a connection to ");
  Serial.println(myDevice->getAddress().toString().c_str());

  pClient = BLEDevice::createClient();
  Serial.println(" - Created client");

  pClient->setClientCallbacks(new MyClientCallback());

  if (pClient->connect(myDevice))
  {
    Serial.println(" - Connected to server");

    BLERemoteService *rs = pClient->getService(serviceUUID);
    if (rs != __null)
    {
      rc = rs->getCharacteristic(charUUID);

      Serial.printf(" readValue: %s", rc->readValue());
      runState = POLL;
      return true;
    }
    else
    {
      Serial.print(" BLERemoteCharacteristic NULL");
    }
  }
  else
  {
    Serial.println(" - Could not connect to server");
  }

  return false;
}

/*
  Prevent concurrent messages and DOS :)
*/
void bleRateLimit()
{
  while (millis() - ble_command_sent < 110)
  {
    taskYIELD();
  }
  ble_command_sent = millis();
}

void play_sound(uint8_t snd)
{
  uint8_t sendvalue[] = {0x08, 0x00, 0x81, 0x01, 0x11, 0x51, 0x01, (uint8_t)snd};
  bleRateLimit();
  rc->writeValue(prepval, sizeof(prepval), false);
  rc->writeValue(sendvalue, sizeof(sendvalue), false);
}

void set_color(uint8_t color)
{
  _state.currentColor = color;
  uint8_t sendvalue[] = {0x08, 0x00, 0x81, 0x11, 0x11, 0x51, 0x00, (uint8_t)color};
  bleRateLimit();
  rc->writeValue(prepval, sizeof(prepval), false);
  rc->writeValue(sendvalue, sizeof(sendvalue), false);
}

void train_direction(int8_t val)
{
  static uint8_t sendvalue[] = {0x08, 0x00, 0x81, 0x00, 0x01, 0x51, 0x00, 0x00}; // stop
  _state.direction = val;
  /*
    values would be (int8_t encoded to hex)
    0x64 |  100  -> fwd fast
    0x32 |   50  -> fwd med
    0x1e |   30  -> fwd slow
    0x00 |    0  -> stop
    0xe2 |  -30  -> rev slow
    0xce |  -50  -> rev med
    0x9c | -100  -> rev fast
  */
  // Serial.printf("train_direction: %d\r\n", val);
  sendvalue[sizeof(sendvalue) - 1] = _state.direction;
  bleRateLimit();
  rc->writeValue(prepval, sizeof(prepval), false);
  rc->writeValue(sendvalue, sizeof(sendvalue), false);
}

void duplo_loop()
{
  _state.poti_raw = analogReadMilliVolts(_config.pin_poti);
  // old
  // _state.direction = (map(_state.poti_raw, _config.milliVoltMin, _config.milliVoltMax, -100, +100) / 10) * 10;

  const int center = (_config.milliVoltMin + _config.milliVoltMax) / 2;
  const int deadband = 100; // mV on each side of center

  int direction = 0;
  if (_state.poti_raw < (center - deadband))
  {
    direction = map(_state.poti_raw, _config.milliVoltMin, center - deadband, -100, 0);
  }
  else if (_state.poti_raw > (center + deadband))
  {
    direction = map(_state.poti_raw, center + deadband, _config.milliVoltMax, 0, 100);
  }
  _state.direction = (direction / 10) * 10;
  switch (runState)
  {
  case SCANNING:
    runState = SCANNING;
    if (millis() - ble_scan_started > 10 * 1000)
    {
      initiate_ble_scan();
    }
    break;
  case CONNECT:
    if (connectToServer())
    {
      Serial.println("We are now connected to the BLE Server.");
      // play_STEAM_WHISTLE();
      // something();
    }
    else
    {
      Serial.println("We have failed to connect to the server; Trying again soon.");
      delay(1000);
    }
    break;
  case POLL:
    static int debounce_button_break = 0;
    static int debounce_button_crossing_whistle = 0;
    static int debounce_button_honk = 0;
    static int debounce_button_steam_whistle = 0;
    static int debounce_button_water = 0;
    static int debounce_button_light = 0;

    if (_config.PIN_BUTTON_BREAK != GPIO_NUM_NC && !debounce_button_break && digitalRead(_config.PIN_BUTTON_BREAK) == 0)
    {
      debounce_button_break = 2; // debounce
      play_sound(SOUND_BREAK);
    }
    if (_config.PIN_BUTTON_CROSSING_WHISTLE != GPIO_NUM_NC && !debounce_button_crossing_whistle && digitalRead(_config.PIN_BUTTON_CROSSING_WHISTLE) == 0)
    {
      debounce_button_crossing_whistle = 2; // debounce
      play_sound(SOUND_CROSSING_WHISTLE);
    }
    if (_config.PIN_BUTTON_HONK != GPIO_NUM_NC && !debounce_button_honk && digitalRead(_config.PIN_BUTTON_HONK) == 0)
    {
      debounce_button_honk = 2; // debounce
      play_sound(SOUND_HONKY);
    }
    if (_config.PIN_BUTTON_STEAM_WHISTLE != GPIO_NUM_NC && !debounce_button_steam_whistle && digitalRead(_config.PIN_BUTTON_STEAM_WHISTLE) == 0)
    {
      debounce_button_steam_whistle = 2; // debounce
      play_sound(SOUND_STEAM_WHISTLE);
    }
    if (_config.PIN_BUTTON_WATER != GPIO_NUM_NC && !debounce_button_water && digitalRead(_config.PIN_BUTTON_WATER) == 0)
    {
      debounce_button_water = 2; // debounce
      play_sound(SOUND_WATERFILL);
    }
    if (_config.PIN_BUTTON_LIGHT != GPIO_NUM_NC && !debounce_button_light && digitalRead(_config.PIN_BUTTON_LIGHT) == 0)
    {
      debounce_button_light = 2; // debounce
      set_color((_state.currentColor + 1) % (COLOR_WHITE + 1));
    }
    static long long last = 0;
    if (millis() - last > 100)
    {
      last = millis();
      train_direction(_state.direction);
    }

    if (debounce_button_break > 0)
    {
      debounce_button_break--;
    }
    if (debounce_button_crossing_whistle > 0)
    {
      debounce_button_crossing_whistle--;
    }
    if (debounce_button_honk > 0)
    {
      debounce_button_honk--;
    }
    if (debounce_button_steam_whistle > 0)
    {
      debounce_button_steam_whistle--;
    }
    if (debounce_button_water > 0)
    {
      debounce_button_water--;
    }
    if (debounce_button_light > 0)
    {
      debounce_button_light--;
    }
    break;
  }
}

void serial_loop()
{
#define _SERIAL_BUFFER_LEN 100
  static uint8_t _serial_buff[_SERIAL_BUFFER_LEN];
  static uint16_t _serial_buff_P = 0;

  while (Serial.available())
  {
    char c = Serial.read();
    _serial_buff[_serial_buff_P++] = c;

    if (c == '\r' || c == '\n')
    {
      if (_serial_buff_P > 1)
      {
        _serial_buff[_serial_buff_P - 1] = 0;
        char *p;
        long converted = strtol((const char *)_serial_buff, &p, 10);
        if (*p)
        {
          Serial.printf("Failed to convert: %s\\n", _serial_buff);
        }
        else
        {
          Serial.printf("read: %d\r\n", converted);
          play_sound(converted);
          // set_color(converted);
        }
      }
      // start over
      _serial_buff_P = _SERIAL_BUFFER_LEN;
    }

    if (_serial_buff_P >= _SERIAL_BUFFER_LEN)
    {
      _serial_buff_P = 0;
      memset(_serial_buff, 0, _SERIAL_BUFFER_LEN);
    }
  }
}

void setup()
{
  Serial.begin(115200);
  Serial.flush();
  delay(10);
  Serial.printf("DuploTrain32 started: %s\r\n", builddate);
  Serial.printf("https://github.com/crathje/DuploTrain32\r\n");

  _config.pin_poti = DEFAULT_PIN_POTI;
  _config.PIN_BUTTON_BREAK = DEFAULT_PIN_BUTTON_BREAK;
  _config.PIN_BUTTON_HONK = DEFAULT_PIN_BUTTON_HONK;
  _config.PIN_BUTTON_WATER = DEFAULT_PIN_BUTTON_WATER;
  _config.PIN_BUTTON_STEAM_WHISTLE = DEFAULT_PIN_BUTTON_STEAM_WHISTLE;
  _config.PIN_BUTTON_CROSSING_WHISTLE = DEFAULT_PIN_BUTTON_CROSSING_WHISTLE;
  _config.PIN_BUTTON_LIGHT = DEFAULT_PIN_BUTTON_LIGHT;

  pinMode(_config.pin_poti, INPUT);
  pinMode(_config.PIN_BUTTON_BREAK, INPUT_PULLUP);
  pinMode(_config.PIN_BUTTON_HONK, INPUT_PULLUP);
  pinMode(_config.PIN_BUTTON_WATER, INPUT_PULLUP);
  pinMode(_config.PIN_BUTTON_STEAM_WHISTLE, INPUT_PULLUP);
  pinMode(_config.PIN_BUTTON_CROSSING_WHISTLE, INPUT_PULLUP);
  pinMode(_config.PIN_BUTTON_LIGHT, INPUT_PULLUP);
  Serial.printf("POTI: %d (min: %dmV max: %dmV) Buttons:: Break: %d Honk: %d Water: %d Steam Whistle: %d Crossing: %d Light: %d\r\n", _config.pin_poti, _config.milliVoltMin, _config.milliVoltMax, //
                _config.PIN_BUTTON_BREAK, _config.PIN_BUTTON_HONK, _config.PIN_BUTTON_WATER, _config.PIN_BUTTON_STEAM_WHISTLE, _config.PIN_BUTTON_CROSSING_WHISTLE, _config.PIN_BUTTON_LIGHT);

  // BLE stuff
  BLEDevice::init("DuploTrain32");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setInterval(1349);
  pBLEScan->setWindow(449);
  initiate_ble_scan();

  // press at least four buttons to enable wifi
  wifiEnabled = (digitalRead(_config.PIN_BUTTON_BREAK) + digitalRead(_config.PIN_BUTTON_HONK) + digitalRead(_config.PIN_BUTTON_WATER) + digitalRead(_config.PIN_BUTTON_STEAM_WHISTLE) + digitalRead(_config.PIN_BUTTON_CROSSING_WHISTLE) + digitalRead(_config.PIN_BUTTON_LIGHT)) <= 2;
  wifiEnabled = true;
  if (wifiEnabled)
  {
    Serial.printf(">= 4 buttons pushed - starting WiFi mode...\r\n");

// got power issues on my cheap dev board
// https://aliexpress.com/item/1005005780805655.html
#ifdef ARDUINO_ESP32C3_DEV
    // check in ESPAsyncWiFiManager\src\ESPAsyncWiFiManager.cpp
    WiFi.setTxPower(WIFI_POWER_5dBm);
#endif
    WiFi.setHostname("DuploTrain32");
    AsyncWiFiManager wifiManager(&webServer, &dns);
    // wifiManager.setCleanConnect(true);
    // wifiManager.resetSettings();

    wifiManager.autoConnect("DuploTrain32");
    // wifiManager.autoConnect();

    Serial.printf("WiFi Connecting");
    while (WiFi.status() != WL_CONNECTED)
    {
      delay(500);
      Serial.print(".");
    }
    Serial.printf("WiFi connected!\n");
    Serial.println(WiFi.localIP());

    // timeSync(TZ_INFO, "pool.ntp.org", "time.nis.gov");

    webServer.on("/", HTTP_GET | HTTP_POST, [](AsyncWebServerRequest *request)
                 {
                   int params = request->params();
                   for (int i = 0; i < params; i++)
                   {
                     const AsyncWebParameter *p = request->getParam(i);
                     Serial.printf("PARAM[%s]: %s\n", p->name().c_str(), p->value().c_str());

                     if (p->name() == "c")
                     {
                       int v = p->value().toInt();
                       set_color(v);
                     }
                     if (p->name() == "s")
                     {
                       int v = p->value().toInt();
                       play_sound(v);
                     }
                   }

                String response = String() + "<a href=\"/update\">update</a><br /><br />" + "<a href=\"/reset\">reset</a><br /><br />"
                          + "Set Color: " + "<a href=\"/?c=" + COLOR_BLACK + "\">BLACK</a> <a href=\"/?c=" + COLOR_PINK + "\">PINK</a> <a href=\"/?c=" + COLOR_PURPLE + "\">PURPLE</a> <a href=\"/?c=" + COLOR_BLUE + "\">BLUE</a> <a href=\"/?c=" + COLOR_LIGHT_BLUE + "\">LIGHT_BLUE</a> <a href=\"/?c=" + COLOR_CYAN + "\">CYAN</a> <a href=\"/?c=" + COLOR_GREEN + "\">GREEN</a> <a href=\"/?c=" + COLOR_YELLOW + "\">YELLOW</a> <a href=\"/?c=" + COLOR_ORANGE + "\">ORANGE</a> <a href=\"/?c=" + COLOR_RED + "\">RED</a> <a href=\"/?c=" + COLOR_WHITE + "\">WHITE</a> <a href=\"/?c=" + COLOR_NONE + "\">NONE</a><br />\r\n" //
                          + "Play Sound: " + "<a href=\"/?s=" + SOUND_BREAK + "\">BREAK</a> <a href=\"/?s=" + SOUND_HONKY + "\">HONKY</a> <a href=\"/?s=" + SOUND_WATERFILL + "\">WATERFILL</a> <a href=\"/?s=" + SOUND_STEAM_WHISTLE + "\">STEAM_WHISTLE</a> <a href=\"/?s=" + SOUND_CROSSING_WHISTLE + "\">CROSSING_WHISTLE</a><br />\r\n" //
                          + "<pre>" + "Color:     " + String(_state.currentColor) + "\r\n" //
                          + "Poti Raw:  " + String(_state.poti_raw) + " (" + String(_config.milliVoltMin) + " | " + String((_config.milliVoltMin + ((_config.milliVoltMax - _config.milliVoltMin) / 2))) + " | " + String(_config.milliVoltMax) + " -> " + String(_state.direction) + ")\r\n" //
                          + "</pre>" + "<small>" + "<i>BUILD: " + builddate + " / ENV: " + PIO_ENV
                          + "<br />BRANCH " + GIT_BRANCH
                          + " / SHA: " + GIT_SHA_SHORT
                          + " / TIME: " + GIT_COMMIT_TIME
                          + "<a href=\"https://github.com/crathje/DuploTrain32\">github</a></i>" + "</small>";
                request->send(200, "text/html", response); });
    webServer.on("/reset", HTTP_GET, [](AsyncWebServerRequest *request)
                 { 
                request->send(200, "text/plain", "RESETTING");
                ESP.restart(); });

    ElegantOTA.setAutoReboot(true);
    ElegantOTA.begin(&webServer);
    webServer.begin();
  }
}

void loop()
{
  duplo_loop();
  serial_loop();
}
