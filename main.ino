/*
  Generasi Teknologi Nasional
  Complete project details at https://RandomNerdTutorials.com/telegram-esp32-cam-photo-arduino/
  
  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files.
  
  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.
*/

// Include necessary libraries for Arduino, WiFi, secure client, camera, Telegram bot, and JSON handling
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_camera.h"
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// WiFi credentials - replace with your actual SSID and password
const char* ssid = "Infinix HOT 50";
const char* password = "12345678";

// Telegram BOT token - get this from BotFather on Telegram
String BOTtoken = "8449040606:AAFfmVqsKP1_8ywdgNnxTrJlMKaS7zuCAIk";

// Chat ID for the Telegram chat - use @myidbot to find your chat ID
String CHAT_ID = "1135349925";

// Flag to indicate if a photo should be sent
bool sendPhoto = false;

// Secure WiFi client for Telegram API
WiFiClientSecure clientTCP;
// Telegram bot instance
UniversalTelegramBot bot(BOTtoken, clientTCP);

// Pin definition for flash LED
#define FLASH_LED_PIN 4
// State of the flash LED (LOW = off, HIGH = on)
bool flashState = LOW;

// Pin definition for PIR sensor
#define PIR_PIN 13
// Pin definition for relay controlling solenoid lock
#define RELAY_PIN 14
// Pin definition for buzzer
#define BUZZER_PIN 15

// State of the relay (LOW = unlocked, HIGH = locked; adjust based on your relay logic)
bool relayState = LOW;
// Variable to track PIR motion detection
bool motionDetected = false;
// Timestamp of the last photo sent to prevent rapid triggering
unsigned long lastPhotoTime = 0;

// Delay between bot requests in milliseconds
int botRequestDelay = 1000;
// Timestamp of the last bot run
unsigned long lastTimeBotRan;

// Camera model configuration for AI Thinker ESP32-CAM
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// Function to configure and initialize the camera
void configInitCamera(){
  // Create camera configuration struct
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  // Assign GPIO pins for camera data lines
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  // Assign GPIO pins for camera control
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  // Set camera clock frequency
  config.xclk_freq_hz = 20000000;
  // Set pixel format to JPEG
  config.pixel_format = PIXFORMAT_JPEG;
  // Set grab mode to latest frame
  config.grab_mode = CAMERA_GRAB_LATEST;

  // Use PSRAM if available for frame buffers to reduce heap usage
  if(psramFound()){
    config.frame_size = FRAMESIZE_VGA;  // VGA with PSRAM
    config.jpeg_quality = 15;
    config.fb_count = 2;  // Use 2 buffers in PSRAM
  } else {
    config.frame_size = FRAMESIZE_QQVGA;  // Very low if no PSRAM
    config.jpeg_quality = 20;
    config.fb_count = 1;
  }
  
  // Initialize the camera with the configuration
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    delay(1000);
    ESP.restart();  // Restart if initialization fails
  }
}

// Function to handle new messages from Telegram
void handleNewMessages(int numNewMessages) {
  // Loop through each new message
  for (int i = 0; i < numNewMessages; i++) {
    // Get the chat ID of the message
    String chat_id = String(bot.messages[i].chat_id);
    // Check if the chat ID matches the authorized one
    if (chat_id != CHAT_ID){
      bot.sendMessage(chat_id, "Unauthorized user", "");  // Send unauthorized message
      continue;  // Skip to next message
    }
    
    // Print the received message text
    String text = bot.messages[i].text;
    
    // Get the sender's name
    String from_name = bot.messages[i].from_name;
    // Handle /start command
    if (text == "/start") {
      String welcome = "Welcome , " + from_name + "\n";
      welcome += "Use the following commands to interact with the ESP32-CAM \n";
      welcome += "/photo : takes a new photo\n";
      welcome += "/lock : activates solenoid lock\n";
      welcome += "/unlock : deactivates solenoid lock\n";
      welcome += "/status : shows current status\n";
      bot.sendMessage(CHAT_ID, welcome, "");  // Send welcome message
    }
    // Handle /lock command to activate solenoid lock
    if (text == "/lock") {
      relayState = HIGH;  // Set relay to HIGH (locked; adjust if needed)
      digitalWrite(RELAY_PIN, relayState);  // Apply to pin
      Serial.println("Solenoid lock activated");
      bot.sendMessage(CHAT_ID, "Solenoid lock activated", "");  // Confirm via Telegram
    }
    // Handle /unlock command to deactivate solenoid lock
    if (text == "/unlock") {
      relayState = LOW;  // Set relay to LOW (unlocked; adjust if needed)
      digitalWrite(RELAY_PIN, relayState);  // Apply to pin
      Serial.println("Solenoid lock deactivated");
      bot.sendMessage(CHAT_ID, "Solenoid lock deactivated", "");  // Confirm via Telegram
    }
    // Handle /status command to show current status
    if (text == "/status") {
      String statusMsg = "Current Status:\n";
      statusMsg += "Solenoid Lock: " + String(relayState ? "LOCKED" : "UNLOCKED") + "\n";
      statusMsg += "Motion Detected: " + String(motionDetected ? "YES" : "NO") + "\n";
      bot.sendMessage(CHAT_ID, statusMsg, "");  // Send status message
    }
    // Handle /photo command to request a photo
    if (text == "/photo") {
      sendPhoto = true;  // Set flag to send photo
    }
  }
}

// Function to send a photo to Telegram (improved with better logging and error handling)
String sendPhotoTelegram() {
  const char* myDomain = "api.telegram.org";
  String response = "";

  camera_fb_t * fb = NULL;

  // Check WiFi connection
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return "WiFi not connected";
  }

  digitalWrite(FLASH_LED_PIN, HIGH);
  delay(50);
  // Discard first frame
  camera_fb_t * temp = esp_camera_fb_get();
  if (temp) esp_camera_fb_return(temp);
  
  fb = esp_camera_fb_get();
  digitalWrite(FLASH_LED_PIN, LOW);

  if (!fb) {
    Serial.println("Camera capture failed");
    return "Camera capture failed";
  }

  Serial.println("Connecting to Telegram...");
  // Connect to Telegram with timeout
  if (!clientTCP.connect(myDomain, 443)) {
    Serial.println("Connection to Telegram failed");
    esp_camera_fb_return(fb);
    return "Connection failed";
  }
  Serial.println("Connected to Telegram");

  // Calculate exact Content-Length
  String boundary = "boundary";
  String head1 = "--" + boundary + "\r\nContent-Disposition: form-data; name=\"chat_id\"\r\n\r\n" + CHAT_ID + "\r\n";
  String head2 = "--" + boundary + "\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"photo.jpg\"\r\nContent-Type: image/jpeg\r\n\r\n";
  String tail = "\r\n--" + boundary + "--\r\n";
  size_t contentLength = head1.length() + head2.length() + fb->len + tail.length();

  // Send headers
  clientTCP.println("POST /bot" + BOTtoken + "/sendPhoto HTTP/1.1");
  clientTCP.println("Host: " + String(myDomain));
  clientTCP.println("Content-Type: multipart/form-data; boundary=" + boundary);
  clientTCP.println("Content-Length: " + String(contentLength));
  clientTCP.println();
  clientTCP.print(head1);
  clientTCP.print(head2);
  
  // Send image in small chunks
  size_t sent = 0;
  while (sent < fb->len) {
    size_t chunk = min((size_t)512, fb->len - sent);
    clientTCP.write(fb->buf + sent, chunk);
    sent += chunk;
  }
  
  clientTCP.print(tail);
  
  esp_camera_fb_return(fb);  // Return buffer immediately

  Serial.println("Photo data sent, waiting for response...");
  // Read response
  unsigned long start = millis();
  while (millis() - start < 5000) {  // Increased timeout to 5 seconds
    if (clientTCP.available()) {
      char c = clientTCP.read();
      response += c;
      if (response.length() > 500) break;  // Limit response size
    }
  }
  clientTCP.stop();
  Serial.println("Response: " + response);
  return response;
}

// Setup function - runs once at startup
void setup(){
  // Disable brownout detector
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); 
  // Initialize serial monitor for debugging
  Serial.begin(115200);

  // Set flash LED pin as output and initialize state
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, flashState);

  // Set PIR pin as input
  pinMode(PIR_PIN, INPUT);

  // Set relay pin as output and initialize state
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, relayState);

  // Set buzzer pin as output and initialize to off
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Configure and initialize the camera
  configInitCamera();

  // Set WiFi mode to station
  WiFi.mode(WIFI_STA);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);
  // Connect to WiFi
  WiFi.begin(ssid, password);
  // Set root certificate for secure connection to Telegram
  clientTCP.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  // Wait for WiFi connection
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println();
  Serial.print("ESP32-CAM IP Address: ");
  Serial.println(WiFi.localIP());  // Print local IP address
}

// Main loop function - single loop to avoid multi-tasking issues
void loop() {
  // Check free heap and restart if low
  if (ESP.getFreeHeap() < 10000) {  // If less than 10KB free heap
    Serial.println("Low heap, restarting...");
    ESP.restart();
  }

  // Check PIR sensor for motion with cooldown
  int pirState = digitalRead(PIR_PIN);
  if (pirState == HIGH && !motionDetected && (millis() - lastPhotoTime > 30000)) {  // 30-second cooldown
    motionDetected = true;
    Serial.println("Motion detected!");
    digitalWrite(BUZZER_PIN, HIGH);
    delay(1000);
    digitalWrite(BUZZER_PIN, LOW);
    sendPhoto = true;
  } else if (pirState == LOW) {
    motionDetected = false;
  }

  // Send photo if requested
  if (sendPhoto) {
    Serial.println("Preparing photo");
    String result = sendPhotoTelegram();
    sendPhoto = false;
    lastPhotoTime = millis();
    Serial.println("Photo sent: " + result);
    delay(5000);  // Delay after sending to allow memory recovery
  }

  // Check for new bot messages at intervals
  if (millis() > lastTimeBotRan + botRequestDelay) {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);  // Get new updates
    while (numNewMessages) {
      Serial.println("got response");
      handleNewMessages(numNewMessages);  // Handle the messages
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);  // Check for more updates
    }
    lastTimeBotRan = millis();  // Update last run time
  }

  delay(500);  // Small delay to prevent tight loop
}
