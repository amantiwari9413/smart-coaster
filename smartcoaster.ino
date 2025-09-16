#include <HX711.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

// Define the pins for DT (DOUT) and SCK (CLK)
#define DT_PIN 33   // Data pin
#define SCK_PIN 25  // Clock pin (supports output)

// Define custom I2C pins
#define SDA_PIN 14  // Custom SDA pin
#define SCL_PIN 27  // Custom SCL pin

// Create an HX711 object
HX711 scale;

// Calibration factor - adjust this based on calibration steps
float calibration_factor = -850; // Adjust after calibration

// Create an LCD object (I2C address 0x27, 16 columns, 2 rows)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// BLE Service and Characteristic UUIDs
#define SERVICE_UUID           "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID    "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// BLE Variables
BLEServer* pServer = NULL;
BLECharacteristic* pCharacteristic = NULL;
bool deviceConnected = false;
bool oldDeviceConnected = false;

// BLE Server Callbacks
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
    };

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
    }
};

void setup() {
  // Initialize serial monitor at 115200 baud rate
  Serial.begin(115200);
  
  // Initialize I2C with custom pins
  Wire.begin(SDA_PIN, SCL_PIN);
  
  // Initialize the HX711 with the defined pins
  scale.begin(DT_PIN, SCK_PIN);
  
  // Set the scale to 1 (no calibration yet)
  scale.set_scale();
  
  // Tare the scale (reset to zero) - ensure no load is on the sensor
  scale.tare();
  
  Serial.println("Scale initialized and tared. Ready to measure.");
  
  // Initialize the LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Weight Scale");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  delay(2000); // Show splash screen for 2 seconds
  
  // Create the BLE Device
  BLEDevice::init("ESP32 Weight Scale");
  
  // Create the BLE Server
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  
  // Create the BLE Service
  BLEService *pService = pServer->createService(SERVICE_UUID);
  
  // Create a BLE Characteristic
  pCharacteristic = pService->createCharacteristic(
                      CHARACTERISTIC_UUID,
                      BLECharacteristic::PROPERTY_READ   |
                      BLECharacteristic::PROPERTY_NOTIFY
                    );
  
  // Create a BLE Descriptor
  pCharacteristic->addDescriptor(new BLE2902());
  
  // Start the service
  pService->start();
  
  // Start advertising
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(false);
  pAdvertising->setMinPreferred(0x0);  // set value to 0x00 to not advertise this parameter
  BLEDevice::startAdvertising();
  Serial.println("Waiting for a client connection to notify...");
}

void loop() {
  // Apply the calibration factor
  scale.set_scale(calibration_factor);
  
  // Get the reading in 'units' (average of 10 readings for stability)
  float weight = scale.get_units(10);
  
  // Convert to grams
  float weight_grams = weight;
  
  // Prepare the weight string
  String weight_str;
  if (weight_grams <= 1000) {
    weight_str = String(weight_grams, 1) + " g";
  } else {
    weight_str = String(weight_grams / 1000, 3) + " kg";
  }
  
  // Update LCD display
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Weight:");
  lcd.setCursor(0, 1);
  lcd.print(weight_str);
  
  // If device is connected, notify the weight via BLE
  if (deviceConnected) {
    pCharacteristic->setValue((uint8_t*)weight_str.c_str(), weight_str.length());
    pCharacteristic->notify();
  }
  
  // Disconnecting
  if (!deviceConnected && oldDeviceConnected) {
    delay(500); // Give the bluetooth stack the chance to get things ready
    pServer->startAdvertising(); // Restart advertising
    Serial.println("Start advertising");
    oldDeviceConnected = deviceConnected;
  }
  
  // Connecting
  if (deviceConnected && !oldDeviceConnected) {
    oldDeviceConnected = deviceConnected;
  }
  
  delay(1000); // Delay 1 second between updates
}