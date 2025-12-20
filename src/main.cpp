// ========================= 项目入口：信息采集 =========================
// 说明：本文件仅进行结构与注释的规范化重构，保证功能完全不变。
// ====================================================================

// ========================= 头文件 =========================
#include "AllSensor.h"
#include "KEY.h"
#include "UI.h"
#include "typedef.h"
#include "weather.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoMqttClient.h>
#include <BluetoothSerial.h>
#include <HTTPClient.h>
#include <TimeLib.h>
#include <WiFi.h>

// ========================= 常量与宏 =========================
// 板载 LED 引脚（沿用原定义，不改变行为）
#define LED 2
// 按键引脚使用 constexpr 常量，避免魔法数字（与原值一致）
static constexpr uint8_t PIN_KEY0 = 25; // KEY0 上拉输入
static constexpr uint8_t PIN_KEY1 = 26; // KEY1 上拉输入
static constexpr uint8_t PIN_KEY2 = 27; // KEY2 上拉输入

// ========================= 配置字符串（保持值不变） =========================
// 说明：集中管理配置项，便于维护；当前行为不依赖下列注释项。
static constexpr const char *BT_NAME  = "Hanlin04";                       // 蓝牙设备名
static constexpr const char *TIME_API = "http://worldtimeapi.org/api/ip"; // 时间 API

// ========================= 全局对象与变量 =========================
BluetoothSerial SerialBT;    // 蓝牙串口
hw_timer_t     *tim0 = NULL; // 定时器0：时钟走时
hw_timer_t     *tim1 = NULL; // 定时器1：按键扫描

WiFiClient wifiClient;             // WiFi 客户端
MqttClient mqttClient(wifiClient); // MQTT 客户端

// 运行时状态
bool    sendData   = true;
uint8_t func_index = 0; // UI 功能索引

// 按键标志（由按键库置位/清零）
uint8_t Key0_flag = 0;
uint8_t Key1_flag = 0;
uint8_t Key2_flag = 0;

// WiFi 信息
const char *wifi_ssid     = "";
const char *wifi_password = "";

// 时钟结构体（外部定义）
extern CLOCK_TypeDef clocktime;

// MQTT 参数
const char broker[]   = "";
int        port       = 1883;
const char outTopic[] = "";

// 发送周期
const long    interval       = 10000;
unsigned long previousMillis = 0;

// MQTT 收到消息缓冲
String inputString = "";

// ========================= 回调与前置声明 =========================
void onMqttMessage(int messageSize);

// 函数指针：当前 UI 操作函数
void (*current_operation_index)();

// 前置声明（保持原签名与行为）
void   wifi_init();
void   service_tim0();
void   service_tim1();
void   timer_init();
void   BT_receivedata_process();
void   timeAdd();
void   timeChoose();
void   timeStop();
void   timeStart();
void   timeOptSet();
void   mqttOnline();
void   timeGet();
String getTimeFromHttp();
void   parseTimeFromJson(String jsonString);

// ========================= 业务：MQTT消息回调 =========================
void onMqttMessage(int messageSize)
{
    // 收到消息，打印主题与元信息
    Serial.print("Received a message with topic '");
    Serial.print(mqttClient.messageTopic());
    Serial.print("', duplicate = ");
    Serial.print(mqttClient.messageDup() ? "true" : "false");
    Serial.print(", QoS = ");
    Serial.print(mqttClient.messageQoS());
    Serial.print(", retained = ");
    Serial.print(mqttClient.messageRetain() ? "true" : "false");
    Serial.print("', length ");
    Serial.print(messageSize);
    Serial.println(" bytes:");

    // 读取消息内容（流式）
    while (mqttClient.available())
    {
        char inChar = (char)mqttClient.read();
        inputString += inChar;
        if (inputString.length() == (size_t)messageSize)
        {
            DynamicJsonDocument json_msg(1024);
            DynamicJsonDocument json_item(1024);
            DynamicJsonDocument json_value(1024);

            deserializeJson(json_msg, inputString);
            String items = json_msg["items"];
            deserializeJson(json_item, items);
            String led = json_item["led"];
            deserializeJson(json_value, led);
            bool value = json_value["value"];

            if (value == 0)
            {
                // 关
                Serial.println("off");
                digitalWrite(4, HIGH);
            }
            else
            {
                // 开
                Serial.println("on");
                digitalWrite(4, LOW);
            }
            inputString = "";
        }
    }
    Serial.println();

    Serial.println();
}

// ========================= 初始化：按键与外设 =========================
static inline void initKeys()
{
    // 按键引脚与库初始化（行为不变）
    pinMode(PIN_KEY0, INPUT_PULLUP);
    pinMode(PIN_KEY1, INPUT_PULLUP);
    pinMode(PIN_KEY2, INPUT_PULLUP);
    Key_Init(KEY0, PIN_KEY0, PULL_UP, &Key0_flag);
    Key_Init(KEY1, PIN_KEY1, PULL_UP, &Key1_flag);
    Key_Init(KEY2, PIN_KEY2, PULL_UP, &Key2_flag);
}

// ========================= Arduino 生命周期 =========================
void setup()
{
    initKeys();
    oled_init();
    // Serial.begin(115200);
    wifi_init();
    while (WiFi.status() != WL_CONNECTED);
    get_weather_forecast();
    SerialBT.begin(BT_NAME); // 使用集中配置的蓝牙名（值不变）
    AllSensor_init();

    // 保留未启用的时间与 MQTT 初始化示例（不改变行为）
    // String response = getTimeFromHttp();
    // if (!response.isEmpty())
    // {
    //   parseTimeFromJson(response);
    //   timer_init();
    //   mqttClient.setId("");
    //   mqttClient.setUsernamePassword("", "");
    //   if (!mqttClient.connect(broker, port))
    //   {
    //     Serial.print("MQTT connection failed! Error code = ");
    //     Serial.println(mqttClient.connectError());
    //     while (1) ;
    //   }
    //   mqttClient.onMessage(onMqttMessage);
    // }
}

void loop()
{
    // 保留原有逻辑：按键状态驱动 UI 与时间设置
    // mqttClient.poll();
    switch (Key_read())
    {
    case KEY0:
        if (func_index == 8)
        {
            // mqttOnline();
            BT_receivedata_process();
        }
        timeAdd();
        func_index = table[func_index].enter; // 按键 enter 按下后的索引号
        timeStop();
        break;
    case KEY1:
        timeChoose();
        func_index = table[func_index].next; // 按键 next 按下后的索引号
        break;
    case KEY2:
        timeStart();
        timeOptSet();
        func_index = table[func_index].back; // 按键 back 按下后的索引号
        break;
    default:
        break;
    }
    // 执行当前索引号所对应的功能函数
    current_operation_index = table[func_index].current_operation;
    (*current_operation_index)();
}

// ========================= 基础服务函数 =========================
void wifi_init() // 用于 WiFi 的连接
{
    WiFi.begin(wifi_ssid, wifi_password);
}

void service_tim0() // 用于时钟走时 1s
{
    clocktime.second++;
    if (clocktime.second == 60)
    {
        clocktime.second = 0;
        clocktime.minute++;
        if (clocktime.minute == 60)
        {
            clocktime.minute = 0;
            clocktime.hour++;
            if (clocktime.hour == 24)
                clocktime.hour = 0;
        }
    }
    // Serial.printf("Time:%02d:%02d:%02d.\r\n", clocktime.hour, clocktime.minute, clocktime.second);
}

void service_tim1() // 用于按键检测 0.01s
{
    Key_scan(KEY0);
    Key_scan(KEY1);
    Key_scan(KEY2);
}

void timer_init() // 初始化两个定时器
{
    tim0 = timerBegin(0, 80, true);
    timerAttachInterrupt(tim0, service_tim0, true);
    timerAlarmWrite(tim0, 1000000, true);
    timerAlarmEnable(tim0);

    tim1 = timerBegin(1, 80, true);
    timerAttachInterrupt(tim1, service_tim1, true);
    timerAlarmWrite(tim1, 10000, true);
    timerAlarmEnable(tim1);
}

void BT_receivedata_process() // 用于蓝牙接收数据的处理
{
    if (SerialBT.connected())
    {
        SerialBT.println("Temp:" + (String)sensorData.Temperature);
        SerialBT.println("Humi:" + (String)sensorData.Humidity);
        SerialBT.println("Lux:" + (String)sensorData.Lux);
    }
}

// ========================= 时间设置相关 =========================
void timeAdd()
{
    if (func_index == 6)
    {
        switch (clocktime.opt)
        {
        case 0:
            clocktime.hour = ++clocktime.hour % 24;
            break;
        case 1:
            clocktime.minute = ++clocktime.minute % 60;
            break;
        case 2:
            clocktime.second = ++clocktime.second % 60;
            break;
        default:
            break;
        }
    }
    if (func_index == 7)
    {
        switch (alarmtime.opt)
        {
        case 0:
            alarmtime.hour = ++alarmtime.hour % 24;
            break;
        case 1:
            alarmtime.minute = ++alarmtime.minute % 60;
            break;
        case 2:
            alarmtime.second = ++alarmtime.second % 60;
            break;
        default:
            break;
        }
    }
}

void timeChoose()
{
    if (func_index == 6)
        clocktime.opt = ++clocktime.opt % 3;
    if (func_index == 7)
        alarmtime.opt = ++alarmtime.opt % 3;
}

void timeStop()
{
    if (func_index == 6 && timerAlarmEnabled(tim0))
        timerAlarmDisable(tim0);
}

void timeStart()
{
    if (func_index == 6 && !timerAlarmEnabled(tim0))
        timerAlarmEnable(tim0);
}

void timeOptSet()
{
    if (func_index == 6 || func_index == 7)
    {
        clocktime.opt = alarmtime.opt = 0;
    }
}

// ========================= MQTT 发送 =========================
void mqttOnline()
{
    unsigned long currentMillis = millis();

    if (currentMillis - previousMillis >= interval)
    {
        previousMillis = currentMillis; // 保存上次发送时间

        String payload;
        // {"params":{"temp":1.22,"humi":22},"version":"1.0.0"}

        DynamicJsonDocument json_msg(512);
        DynamicJsonDocument json_data(512);

        json_data["Temp"] = (float)sensorData.Temperature;
        json_data["Humi"] = (float)sensorData.Humidity;
        json_data["Lux"]  = (int)sensorData.Lux;

        json_msg["params"]  = json_data;
        json_msg["version"] = "1.0.0";

        serializeJson(json_msg, payload);

        Serial.print("Sending message to topic: ");
        Serial.println(outTopic);
        Serial.println(payload);

        bool retained = false;
        int  qos      = 1;
        bool dup      = false;

        mqttClient.beginMessage(outTopic, payload.length(), retained, qos, dup);
        mqttClient.print(payload);
        mqttClient.endMessage();

        Serial.println();
    }
}

// ========================= 时间获取与解析 =========================
String getTimeFromHttp()
{
    String      timeStr;
    HTTPClient  http;
    const char *apiURL = TIME_API; // 使用集中配置的 API（值不变）
    http.begin(apiURL);
    int httpResponseCode = http.GET();
    if (httpResponseCode > 0)
        timeStr = http.getString();
    else
        Serial.printf("Error code: %s", http.errorToString(httpResponseCode).c_str());
    http.end();
    return timeStr;
}

void parseTimeFromJson(String jsonString)
{
    int    idxStart    = jsonString.indexOf("\"datetime\":\"") + 12;
    int    idxEnd      = jsonString.indexOf("\"", idxStart);
    String datetimeStr = jsonString.substring(idxStart, idxEnd);

    // 解析日期时间字符串
    struct tm timeinfo;
    sscanf(datetimeStr.c_str(), "%d-%d-%dT%d:%d:%d", &timeinfo.tm_year, &timeinfo.tm_mon, &timeinfo.tm_mday, &timeinfo.tm_hour, &timeinfo.tm_min, &timeinfo.tm_sec);

    // 调整 tm_year 和 tm_mon
    timeinfo.tm_year -= 1900; // tm_year 是自 1900 年起的年数
    timeinfo.tm_mon--;        // tm_mon 从 0 开始

    // 更新当前时间结构体
    clocktime.hour   = timeinfo.tm_hour;
    clocktime.minute = timeinfo.tm_min;
    clocktime.second = timeinfo.tm_sec;

    // 输出当前时间（保留空函数体）
}
