# Smart Pet Feeder

An automated pet feeder built on ESP32 and Arduino IoT Cloud. It feeds your pet on a timer, lets you trigger feeding remotely from a dashboard, and monitors food level in real time.

---

## Photos

> Add your build photos here, for example:
>
> `![Smart Pet Feeder](images/feeder.jpg)`
>
> Put image files in an `images/` folder. A short demo video link works well too.

---

## Wiring Diagram

```mermaid
flowchart LR
    ESP[ESP32]
    ESP -- GPIO 13 --> SERVO[Servo motor<br/>food gate]
    ESP -- GPIO 26 TRIG --> US[Ultrasonic sensor<br/>HC-SR04]
    US -- GPIO 27 ECHO --> ESP
    BTN[Push button] -- GPIO 4 --> ESP
    ESP -- GPIO 5 --> BUZ[Buzzer]
    ESP -- GPIO 18 / 19 / 23 --> LED[RGB LED]
    WATER[Water level sensor] -- GPIO 34 --> ESP
    ESP <-. Wi-Fi .-> CLOUD[Arduino IoT Cloud<br/>dashboard]
    ESP -. HTTPS .-> TG[Telegram bot]
```

The button uses the ESP32's internal pull-up, so wire it between GPIO 4 and GND.

---

## Hardware Connections

| Component | ESP32 Pin | Role |
|---|---|---|
| Servo motor | GPIO 13 | Opens and closes the food gate |
| Ultrasonic TRIG | GPIO 26 | Sends trigger pulse |
| Ultrasonic ECHO | GPIO 27 | Reads echo pulse |
| Push button | GPIO 4 | Physical manual feed trigger |
| Buzzer | GPIO 5 | Beeps on each feed |
| RGB LED red | GPIO 18 | Food level indicator |
| RGB LED green | GPIO 19 | Food level indicator |
| RGB LED blue | GPIO 23 | Food level indicator |
| Water level sensor | GPIO 34 | Reads water bowl level |

---

## Cloud Variables

| Variable | Type | Permission | Direction | Dashboard Widget |
|---|---|---|---|---|
| `foodLevel` | Integer | Read Only | ESP32 to Cloud | Gauge, min 0 max 100 |
| `waterLevel` | Integer | Read Only | ESP32 to Cloud | Gauge, min 0 max 100 |
| `feedNow` | Boolean | Read and Write | Cloud to ESP32 | Switch |
| `resetTimer` | Boolean | Read and Write | Cloud to ESP32 | Switch |
| `timerSeconds` | Integer | Read and Write | Cloud to ESP32 | Slider, min 5 max 86400 |

---

## Bidirectional Communication

**ESP32 to Cloud:** the ultrasonic sensor reads the food level every 2 seconds. The ESP32 converts the distance to a percentage and assigns it to `foodLevel`. Arduino IoT Cloud syncs this to the dashboard automatically.

```cpp
foodLevel = getStableFoodLevel();
```

**Cloud to ESP32:** when you toggle a switch or adjust the slider on the dashboard, Arduino IoT Cloud calls the matching callback on the ESP32.

```cpp
void onFeedNowChange() {
  if (feedNow) {
    manualFeed();
    feedNow = false;
  }
}
```

---

## LED Food Level Indicators

| Food Level | LED Color |
|---|---|
| 60% to 100% | Green |
| 30% to 59% | Yellow |
| Below 30% | Blinking red |

---

## How It Works

1. ESP32 connects to Wi-Fi and Arduino IoT Cloud.
2. Ultrasonic sensor reads food level every 2 seconds and updates the dashboard gauge.
3. A countdown timer auto-feeds when it reaches zero. Servo opens, buzzer beeps, Telegram notification sent, timer resets.
4. Manual feed triggers from the physical button or the dashboard switch. Servo opens and buzzer beeps.
5. Dashboard slider sets the feed interval from 5 seconds up to 24 hours. On power-up the interval defaults to 1 hour until the dashboard value syncs.
6. RGB LED updates color based on current food level continuously.

---

## Required Libraries

- `ArduinoIoTCloud`
- `Arduino_ConnectionHandler`
- `ESP32Servo`

---

## Setup

1. Copy `arduino_secrets.example.h` to `arduino_secrets.h`.
2. Fill in your Wi-Fi, Arduino IoT Cloud and Telegram values.
3. Open `SmartPetFeeder.ino` in the Arduino IDE and upload to the ESP32.
4. Calibrate the water sensor: open the Serial Monitor at 115200 baud, note the `Water raw` value with the bowl empty and then full, and set `WATER_RAW_EMPTY` and `WATER_RAW_FULL` in `SmartPetFeeder.ino`.

`arduino_secrets.h` is listed in `.gitignore`, so your credentials stay local.

---

## Security Note

Never share or commit these values: Wi-Fi password, Arduino device key, Telegram bot token, Telegram chat ID. If any were already shared, regenerate the device key and bot token immediately.

---

## Future Improvements

- Feeding schedule by time of day instead of a countdown
- Weight sensor (load cell) to measure exact portion size
- Feeding history log on the dashboard
- Low food Telegram alert, like the existing water alert
- 3D-printed enclosure

---

## License

MIT. See [LICENSE](LICENSE).
