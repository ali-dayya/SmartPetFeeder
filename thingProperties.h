#include <ArduinoIoTCloud.h>
#include <Arduino_ConnectionHandler.h>
#include "arduino_secrets.h"

const char DEVICE_LOGIN_NAME[]  = SECRET_DEVICE_LOGIN_NAME;

const char SSID[]               = SECRET_SSID;
const char PASS[]               = SECRET_PASS;
const char DEVICE_KEY[]         = SECRET_DEVICE_KEY;

void onTimerSecondsChange();
void onFeedNowChange();
void onResetTimerChange();

int foodLevel;
int waterLevel;
int timerSeconds;
bool feedNow;
bool resetTimer;

void initProperties(){
  ArduinoCloud.setBoardId(DEVICE_LOGIN_NAME);
  ArduinoCloud.setSecretDeviceKey(DEVICE_KEY);
  ArduinoCloud.addProperty(foodLevel, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(waterLevel, READ, ON_CHANGE, NULL);
  ArduinoCloud.addProperty(timerSeconds, READWRITE, ON_CHANGE, onTimerSecondsChange);
  ArduinoCloud.addProperty(feedNow, READWRITE, ON_CHANGE, onFeedNowChange);
  ArduinoCloud.addProperty(resetTimer, READWRITE, ON_CHANGE, onResetTimerChange);
}

WiFiConnectionHandler ArduinoIoTPreferredConnection(SSID, PASS);