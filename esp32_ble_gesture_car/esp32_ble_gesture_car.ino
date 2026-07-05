#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

const int EA = 23;
const int EB = 25;
const int IN1 = 18;
const int IN2 = 19;
const int IN3 = 32;
const int IN4 = 33;

const int PWM_FREQ = 1000;
const int PWM_RESOLUTION = 8;
const int MOTOR_SPEED = 190;

const char *DEVICE_NAME = "ESP32_GESTURE_CAR";
const char *SERVICE_UUID = "7b2f1b74-8f1d-4d4f-8c18-7a3d7f7b6a10";
const char *COMMAND_UUID = "2d2f88c4-bd2a-4f4a-8c9f-87d79c1c2a11";

BLEAdvertising *advertising = nullptr;
bool deviceConnected = false;

void setMotorSpeed(int speedValue) {
  int speed = constrain(speedValue, 0, 255);
  ledcWrite(EA, speed);
  ledcWrite(EB, speed);
}

void stopCar() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void forward() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void back() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void left() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void right() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

void runCommand(char command) {
  switch (command) {
    case 'F':
      forward();
      Serial.println("Forward");
      break;
    case 'B':
      back();
      Serial.println("Back");
      break;
    case 'L':
      left();
      Serial.println("Left");
      break;
    case 'R':
      right();
      Serial.println("Right");
      break;
    default:
      stopCar();
      Serial.println("Stop");
      break;
  }
}

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) {
    deviceConnected = true;
    Serial.println("Phone connected");
  }

  void onDisconnect(BLEServer *server) {
    deviceConnected = false;
    stopCar();
    Serial.println("Phone disconnected");
    delay(300);
    advertising->start();
  }
};

class CommandCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) {
    String value = characteristic->getValue();
    if (value.length() == 0) return;
    runCommand(value[0]);
  }
};

void setupMotors() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  ledcAttach(EA, PWM_FREQ, PWM_RESOLUTION);
  ledcAttach(EB, PWM_FREQ, PWM_RESOLUTION);
  setMotorSpeed(MOTOR_SPEED);
  stopCar();
}

void setupBle() {
  BLEDevice::init(DEVICE_NAME);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  BLEService *service = server->createService(SERVICE_UUID);
  BLECharacteristic *commandCharacteristic = service->createCharacteristic(
    COMMAND_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE
  );

  commandCharacteristic->setCallbacks(new CommandCallbacks());
  commandCharacteristic->setValue("S");
  service->start();

  advertising = server->getAdvertising();
  advertising->addServiceUUID(SERVICE_UUID);
  advertising->setScanResponse(true);
  advertising->start();
}

void setup() {
  Serial.begin(115200);
  setupMotors();
  setupBle();

  Serial.println("BLE robot ready");
  Serial.print("Device name: ");
  Serial.println(DEVICE_NAME);
}

void loop() {
  delay(1000);
}
