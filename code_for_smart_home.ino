/*****************************************************
 * Multi-device ESP RainMaker Setup on Arduino IDE
 * Devices:
 *  - Living room and Bedroom Light (AUTO via LDR)
 *  - Toilet Light (AUTO via PIR)
 *  - Room Fan (AUTO via Temperature sensor)
 *  - Temperature and Humidity Sensor
 *  - Switch for Socket Outlet
 *  - Living room recess light
 *****************************************************/

#include <Arduino.h>
#include <string.h>
#include <ezButton.h>
#include "RMaker.h"
#include "WiFiProv.h"
#include <DHT.h>
#include <Wire.h>
#include <SPI.h>
#include "WiFi.h"
#include "AppInsights.h"
#include <LiquidCrystal_I2C.h>



#define DEFAULT_POWER_MODE true
const char *service_name = "PROV_1234";
const char *pop = "abcd1234";

// ----------------- Pin Assignments -----------------
static int ROOM_LIGHT_PIN = 4;
static int CORRIDOR_LIGHT_PIN = 18;
static int FAN_PIN = 19;
static int TEMP_SENSOR_PIN = 32;
static int BEDROOM_LIGHT_PIN = 15;
static int ROPE_LIGHT_PIN = 16;
static int SWITCH_PIN = 17;

#define ROOM_LDR_PIN       33
#define PIR_PIN            23

// ----------------- Pushbutton Pins (momentary) -----------------
#define BTN_ROOM_LIGHT_PIN     25
#define BTN_CORRIDOR_LIGHT_PIN 26
#define BTN_FAN_PIN            27
#define BTN_BEDROOM_LIGHT_PIN  12
#define BTN_ROPE_LIGHT_PIN     13
#define BTN_SWITCH             14

// ----------------- Thresholds -----------------
#define LDR_ON_THRESH      3000
#define LDR_OFF_THRESH     1500
#define TEMP_ON_THRESH     29.5   // °C
#define TEMP_OFF_THRESH    27.5

// ----------------- Auto Intervals in milliseconds -----------------
#define ROOM_LDR_INTERVAL_MS   2000
#define PIR_INTERVAL_MS        200
#define TEMP_INTERVAL_MS       2000
#define sensorInterval         10000
#define minimum_on             10000

// ----------------- Debounce settings -----------------
#define DEBOUNCE_TIME 50


ezButton button1(BTN_ROOM_LIGHT_PIN);
ezButton button2(BTN_CORRIDOR_LIGHT_PIN);
ezButton button3(BTN_FAN_PIN);
ezButton button4(BTN_BEDROOM_LIGHT_PIN);
ezButton button5(BTN_ROPE_LIGHT_PIN);
ezButton button6(BTN_SWITCH);

// --------- Indicating our temperature sensor pin ---------
DHT dht(TEMP_SENSOR_PIN, DHT22);

LiquidCrystal_I2C lcd(0x27, 16, 2);

const long welcomeDuration = 3000; // Display welcome message for 3 seconds
bool welcomeMessageShown = false;
unsigned long welcomeStartTime = 0;

// ----------------- State Variables -----------------
bool roomLightState = false; 
bool corridorLightState = false;
bool fanState = false;
bool roomLightAuto = true;
bool corridorLightAuto = true;
bool fanAuto = true;
bool bedroomLightState = false;
bool bedroomLightAuto = true;
bool ropeLightState = false;
bool switchState = false;

//----------------------Test for Response Time --------------
unsigned long actionTime_pushbutton;
unsigned long actionTime_app;
unsigned long actionTime_temp;
unsigned long actionTime_motion;
unsigned long actionTime_ldr;
unsigned long responseTime_pushbutton;
unsigned long responseTime_app;
unsigned long responseTime_temp;
unsigned long responseTime_motion;
unsigned long responseTime_ldr;
unsigned long deltaTime_pushbutton;
unsigned long deltaTime_app;
unsigned long deltaTime_temp;
unsigned long deltaTime_motion;
unsigned long deltaTime_ldr;


// ----------------- RainMaker Devices -----------------

static LightBulb *roomLight = NULL;
static LightBulb *corridorLight = NULL;
static Device *fan = NULL;
static TemperatureSensor *temp = NULL;
static TemperatureSensor *humidity = NULL;
static LightBulb *bedroomLight = NULL;
static LightBulb *ropeLight = NULL;
static Switch *mySwitch = NULL;

void sysProvEvent(arduino_event_t *sys_event) {
  switch (sys_event->event_id) {
    case ARDUINO_EVENT_PROV_START:
#if CONFIG_IDF_TARGET_ESP32S2
      Serial.printf("\nProvisioning Started with name \"%s\" and PoP \"%s\" on SoftAP\n", service_name, pop);
      WiFiProv.printQR(service_name, pop, "softap");
#else
      Serial.printf("\nProvisioning Started with name \"%s\" and PoP \"%s\" on BLE\n", service_name, pop);
      WiFiProv.printQR(service_name, pop, "ble");
#endif
      break;
    case ARDUINO_EVENT_PROV_INIT:         WiFiProv.disableAutoStop(10000); break;
    case ARDUINO_EVENT_PROV_CRED_SUCCESS: WiFiProv.endProvision(); break;
    default:                              ;
  }
}

// ----------------- Callback -----------------
void write_callback(Device *device, Param *param, const param_val_t val, void *priv_data, write_ctx_t *ctx) {
    actionTime_app = micros();
    const char *device_name = device->getDeviceName();
    const char *param_name  = param->getParamName();

    // --- Room Light ---
    if (strcmp(device_name, "Living Room light") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            if (roomLightAuto) {
                // Ignore toggle in auto mode, revert to old state
                roomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, roomLightState);
                return;
            } else {
                roomLightState = val.val.b;
                digitalWrite(ROOM_LIGHT_PIN, roomLightState ? HIGH : LOW);
                responseTime_app = micros();
                deltaTime_app = responseTime_app - actionTime_app;
                Serial.print(deltaTime_app);
                Serial.println(" is the response time");

            }
        } else if (strcmp(param_name, "Automatic Mode") == 0) {
            roomLightAuto = val.val.b;
        }
    }

    // --- Corridor Light ---
    else if (strcmp(device_name, "Toilet Light") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            if (corridorLightAuto) {
                corridorLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, corridorLightState);
                return;
            } else {
                corridorLightState = val.val.b;
                digitalWrite(CORRIDOR_LIGHT_PIN, corridorLightState ? HIGH : LOW);
            }
        } else if (strcmp(param_name, "Automatic Mode") == 0) {
            corridorLightAuto = val.val.b;
        }
    }

    // --- Fan ---
    else if (strcmp(device_name, "Air Conditioning") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            if (fanAuto) {
                fan->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, fanState);
                return;
            } else {
                fanState = val.val.b;
                digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
            }
        } else if (strcmp(param_name, "Automatic Mode") == 0) {
            fanAuto = val.val.b;
        }
    }
    
    // --- Bedroom Light ---
    else if (strcmp(device_name, "Bedroom Light") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            if (roomLightAuto) {
                // Ignore toggle in auto mode, revert to old state
                bedroomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, bedroomLightState);
                return;
            } else {
                bedroomLightState = val.val.b;
                digitalWrite(BEDROOM_LIGHT_PIN, bedroomLightState ? HIGH : LOW);
            }
        } else if (strcmp(param_name, "Automatic Mode") == 0) {
            bedroomLightAuto = val.val.b;
        }
    }

    // --- Rope Light ---
    else if (strcmp(device_name, "Recess Light") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            ropeLightState = val.val.b;
            digitalWrite(ROPE_LIGHT_PIN, ropeLightState ? HIGH : LOW);
            }
    }

    // --- Switch ---
    else if (strcmp(device_name, "Socket Outlet") == 0) {
        if (strcmp(param_name, "Power") == 0) {
            switchState = val.val.b;
            digitalWrite(SWITCH_PIN, switchState ? HIGH : LOW);
            }
    }

    param->updateAndReport(val);
}


// ----------------- Setup -----------------
void setup() {
    Serial.begin(115200);

    dht.begin();
    lcd.init();
    lcd.backlight();
    welcomeStartTime = millis();

    // Pin setup
    pinMode(ROOM_LIGHT_PIN, OUTPUT);    
    digitalWrite(ROOM_LIGHT_PIN, LOW);
    pinMode(ROOM_LDR_PIN, INPUT);
    pinMode(CORRIDOR_LIGHT_PIN, OUTPUT); 
    digitalWrite(CORRIDOR_LIGHT_PIN, LOW);
    pinMode(PIR_PIN, INPUT);
    pinMode(FAN_PIN, OUTPUT);           
    digitalWrite(FAN_PIN, LOW);
    pinMode(TEMP_SENSOR_PIN, INPUT);
    pinMode(BEDROOM_LIGHT_PIN, OUTPUT);    
    digitalWrite(BEDROOM_LIGHT_PIN, LOW);
    pinMode(ROPE_LIGHT_PIN, OUTPUT);    
    digitalWrite(ROPE_LIGHT_PIN, LOW);
    pinMode(SWITCH_PIN, OUTPUT);    
    digitalWrite(SWITCH_PIN, LOW);


    button1.setDebounceTime(DEBOUNCE_TIME);
    button2.setDebounceTime(DEBOUNCE_TIME);
    button3.setDebounceTime(DEBOUNCE_TIME);
    button4.setDebounceTime(DEBOUNCE_TIME);
    button5.setDebounceTime(DEBOUNCE_TIME);
    button6.setDebounceTime(DEBOUNCE_TIME);

    // RainMaker init
    Node my_node;
    my_node = RMaker.initNode("Smart Home");
    
    // Initialize switch device
    roomLight = new LightBulb("Living Room light", &ROOM_LIGHT_PIN);
    corridorLight = new LightBulb("Toilet Light", &CORRIDOR_LIGHT_PIN);
    fan = new Device("Air Conditioning", NULL, &FAN_PIN);
    temp = new TemperatureSensor("Temperature", &TEMP_SENSOR_PIN);
    humidity = new TemperatureSensor("Humidity", &TEMP_SENSOR_PIN);
    bedroomLight = new LightBulb("Bedroom Light", &BEDROOM_LIGHT_PIN);
    ropeLight = new LightBulb("Recess Light", &ROPE_LIGHT_PIN);
    mySwitch = new Switch("Socket Outlet", &SWITCH_PIN);



    if (!temp) {
        return;
    }
    if (!humidity) {
        return;
    }
    if (!roomLight) {
        return;
    }
    if (!ropeLight) {
        return;
    }
    if (!mySwitch) {
        return;
    }
    if (!bedroomLight) {
        return;
    }
    if (!fan) {
        return;
    }
    if (!corridorLight) {
        return;
    }

    fan->addNameParam();
    fan->addPowerParam(DEFAULT_POWER_MODE);
    fan->assignPrimaryParam(fan->getParamByName(ESP_RMAKER_DEF_POWER_NAME));

    Param fanMode("Automatic Mode", "bool", value(true), PROP_FLAG_READ | PROP_FLAG_WRITE);
    Param corridorMode("Automatic Mode", "bool", value(true), PROP_FLAG_READ | PROP_FLAG_WRITE);
    Param roomMode("Automatic Mode", "bool", value(true), PROP_FLAG_READ | PROP_FLAG_WRITE);
    Param bedroomMode("Automatic Mode", "bool", value(true), PROP_FLAG_READ | PROP_FLAG_WRITE);

    roomMode.addUIType(ESP_RMAKER_UI_TOGGLE);
    bedroomMode.addUIType(ESP_RMAKER_UI_TOGGLE);
    corridorMode.addUIType(ESP_RMAKER_UI_TOGGLE);
    fanMode.addUIType(ESP_RMAKER_UI_TOGGLE);
    fan->addParam(fanMode);
    corridorLight->addParam(corridorMode);
    roomLight->addParam(roomMode);
    bedroomLight->addParam(bedroomMode);


    roomLight->addCb(write_callback);
    corridorLight->addCb(write_callback);
    fan->addCb(write_callback);
    bedroomLight->addCb(write_callback);
    ropeLight->addCb(write_callback);
    mySwitch->addCb(write_callback);

    // Add devices to node
    my_node.addDevice(*roomLight);
    my_node.addDevice(*corridorLight);
    my_node.addDevice(*fan);
    my_node.addDevice(*temp);
    my_node.addDevice(*humidity);
    my_node.addDevice(*bedroomLight);
    my_node.addDevice(*ropeLight);
    my_node.addDevice(*mySwitch);

    RMaker.enableOTA(OTA_USING_PARAMS);
    RMaker.enableTZService();
    RMaker.enableSchedule();
    RMaker.enableScenes();

    RMaker.start();

    WiFi.onEvent(sysProvEvent);  // Will call sysProvEvent() from another thread.
#if CONFIG_IDF_TARGET_ESP32S2
  WiFiProv.beginProvision(NETWORK_PROV_SCHEME_SOFTAP, NETWORK_PROV_SCHEME_HANDLER_NONE, NETWORK_PROV_SECURITY_1, pop, service_name);
#else
  WiFiProv.beginProvision(NETWORK_PROV_SCHEME_BLE, NETWORK_PROV_SCHEME_HANDLER_FREE_BTDM, NETWORK_PROV_SECURITY_1, pop, service_name);
#endif
}

// ----------------- Loop -----------------
void loop() {
    static unsigned long last_room = 0, last_pir = 0, last_temp = 0, lastSensorUpdate = 0, last_offlight = 0; 
    unsigned long now = millis();

    // --- Check if it's time to display the welcome message ---
    if (!welcomeMessageShown) {
        if (millis() - welcomeStartTime < welcomeDuration) {
            // Display the welcome message
            lcd.setCursor(0, 0);
            lcd.print("Welcome to Richman");
            lcd.setCursor(0, 1);
            lcd.print("Home Automation");
            } 
        else {
            // Clear the LCD after the timer expires and set flag
            lcd.clear();
            welcomeMessageShown = true;
    }
  }

    button1.loop();
    button2.loop();
    button3.loop();
    button4.loop();
    button5.loop();
    button6.loop();

    // --- Check momentary buttons with debounce ---
    if (button1.isPressed()){
        roomLightAuto = false;
        roomLightState = !roomLightState;
        digitalWrite(ROOM_LIGHT_PIN, roomLightState ? HIGH : LOW);
        roomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, roomLightState);
        roomLight->updateAndReportParam("Automatic Mode", roomLightAuto);
        Serial.printf("Button 1 was pressed\n");
    }

    if (button2.isPressed()){
        corridorLightAuto = false;
        corridorLightState = !corridorLightState;
        digitalWrite(CORRIDOR_LIGHT_PIN, corridorLightState ? HIGH : LOW);
        corridorLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, corridorLightState);
        corridorLight->updateAndReportParam("Automatic Mode", corridorLightAuto);
        Serial.printf("Button 2 was pressed\n");
    }

    if (button3.isPressed()){
        fanAuto = false;
        fanState = !fanState;
        digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
        fan->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, fanState);
        fan->updateAndReportParam("Automatic Mode", fanAuto);
        Serial.printf("Button 3 was pressed\n");
    }
    
    if (button4.isPressed()){
        bedroomLightAuto = false;
        bedroomLightState = !bedroomLightState;
        digitalWrite(BEDROOM_LIGHT_PIN, bedroomLightState ? HIGH : LOW);
        bedroomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, bedroomLightState);
        bedroomLight->updateAndReportParam("Automatic Mode", bedroomLightAuto);
        Serial.printf("Button 4 was pressed\n");
    }

    if (button5.isPressed()){
        ropeLightState = !ropeLightState;
        digitalWrite(ROPE_LIGHT_PIN, ropeLightState ? HIGH : LOW);
        ropeLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, ropeLightState);
        Serial.printf("Button 5 was pressed\n");
    }

    if (button6.isPressed()){
        actionTime_pushbutton = micros();
        switchState = !switchState;
        digitalWrite(SWITCH_PIN, switchState ? HIGH : LOW);
        responseTime_pushbutton = micros();
        deltaTime_pushbutton = responseTime_pushbutton - actionTime_pushbutton;
        Serial.print(deltaTime_pushbutton);
        Serial.println(" is the response time ");

        mySwitch->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, switchState);
        Serial.printf("Button 6 was pressed\n");
    }





    // Room and Bedroom Light (LDR)
    if (now - last_room >= ROOM_LDR_INTERVAL_MS) {
        last_room = now;
        int roomLdrValue = analogRead(ROOM_LDR_PIN);
        actionTime_ldr = micros();

        if (roomLightAuto) {
            bool shouldTurnRoomLightOn = roomLightState;
            if (roomLdrValue > LDR_ON_THRESH) shouldTurnRoomLightOn = true;
            else if (roomLdrValue < LDR_OFF_THRESH) shouldTurnRoomLightOn = false;
            if (shouldTurnRoomLightOn != roomLightState) {
                roomLightState = shouldTurnRoomLightOn;
                digitalWrite(ROOM_LIGHT_PIN, roomLightState ? HIGH : LOW);
                responseTime_ldr = micros();
                deltaTime_ldr = responseTime_ldr - actionTime_ldr;
                Serial.print(deltaTime_ldr);
                Serial.println(" is the response time");
                roomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, roomLightState);
            }
        }

        if (bedroomLightAuto) {
            bool shouldTurnBedroomLightOn = bedroomLightState;
            if (roomLdrValue > LDR_ON_THRESH) shouldTurnBedroomLightOn = true;
            else if (roomLdrValue < LDR_OFF_THRESH) shouldTurnBedroomLightOn = false;
            if (shouldTurnBedroomLightOn != bedroomLightState) {
                bedroomLightState = shouldTurnBedroomLightOn;
                digitalWrite(BEDROOM_LIGHT_PIN, bedroomLightState ? HIGH : LOW);
                bedroomLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, bedroomLightState);
            }
        }
    }


    // Corridor Light (PIR)
    if (now - last_pir >= PIR_INTERVAL_MS) {
        last_pir = now;
        bool pirMotionDetected = digitalRead(PIR_PIN);
        if (corridorLightState != pirMotionDetected){
            actionTime_motion = micros();
            
            if (corridorLightAuto) {
                if (!pirMotionDetected){
                    if (now - last_offlight >= minimum_on) {
                        corridorLightState = pirMotionDetected;
                        digitalWrite(CORRIDOR_LIGHT_PIN, corridorLightState ? HIGH : LOW);
                        corridorLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, corridorLightState);
                        }
                }else{
                    last_offlight = now;
                    corridorLightState = pirMotionDetected;
                    digitalWrite(CORRIDOR_LIGHT_PIN, corridorLightState ? HIGH : LOW);
                    responseTime_motion = micros();
                    deltaTime_motion = responseTime_motion - actionTime_motion;
                    Serial.print(deltaTime_motion);
                    Serial.println(" is the response time ");
                    corridorLight->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, corridorLightState);
                }
        }
        }
    }

    // Fan (Temp)
    if (now - last_temp >= TEMP_INTERVAL_MS) {
        last_temp = now;
        float roomTemperatureC = dht.readTemperature();
        actionTime_temp = micros();

        if (!isnan(roomTemperatureC)) {

            if (fanAuto) {
                bool shouldTurnFanOn = fanState;
                if (roomTemperatureC > TEMP_ON_THRESH) shouldTurnFanOn = true;
                else if (roomTemperatureC < TEMP_OFF_THRESH) shouldTurnFanOn = false;
                if (shouldTurnFanOn != fanState) {
                    fanState = shouldTurnFanOn;
                    digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
                    responseTime_temp = micros();
                    deltaTime_temp = responseTime_temp - actionTime_temp;
                    Serial.print(deltaTime_temp);
                    Serial.println( " is The response time");

                    fan->updateAndReportParam(ESP_RMAKER_DEF_POWER_NAME, fanState);
                }
            }
        }
    }

    // --- Sensor updates: rate limited ---
    if (now - lastSensorUpdate >= sensorInterval) {
        lastSensorUpdate = now;
        
        float h = dht.readHumidity();
        float t = dht.readTemperature();
        Serial.printf("The temperature is %f and the humidity is %f. \n", t, h);

        if (!isnan(h) && !isnan(t)) {

            temp->updateAndReportParam(ESP_RMAKER_DEF_TEMPERATURE_NAME, t);
            humidity->updateAndReportParam(ESP_RMAKER_DEF_TEMPERATURE_NAME, h);
        }
        
        if (welcomeMessageShown){
            // Check if any reads failed
            if (isnan(h) || isnan(t)) {
                lcd.clear();
                lcd.setCursor(0, 0);
                lcd.print("Failed to read");
                lcd.setCursor(0, 1);
                lcd.print("from DHT sensor!");
                } else {
                    // Display temperature and humidity
                    lcd.clear();
                    lcd.setCursor(0, 0);
                    lcd.print("Temp: ");
                    lcd.print(t);
                    lcd.print((char)223); // degree symbol
                    lcd.print("C");
                    
                    lcd.setCursor(0, 1);
                    lcd.print("Humidity: ");
                    lcd.print(h);
                    lcd.print("%");
                    }
        }
    }

    vTaskDelay(pdMS_TO_TICKS(50)); // Yield instead of delay
}
