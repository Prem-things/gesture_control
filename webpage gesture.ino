#include <WiFi.h>
#include <WebServer.h>

// Motor driver pins
const int EA = 23;
const int EB = 25;
const int IN1 = 18;
const int IN2 = 19;
const int IN3 = 32;
const int IN4 = 33;

// ESP32 access point details
const char *AP_SSID = "ESP32_GESTURE_CAR";
const char *AP_PASSWORD = "12345678";

WebServer server(80);

const int PWM_FREQ = 1000;
const int PWM_RESOLUTION = 8;
int motorSpeed = 190;

const char PAGE_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Gesture Robot</title>
  <style>
    :root {
      color-scheme: dark;
      font-family: Arial, Helvetica, sans-serif;
      background: #101418;
      color: #f4f7f9;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      display: grid;
      grid-template-rows: auto 1fr auto;
      background: #101418;
    }
    header {
      padding: 14px 16px;
      border-bottom: 1px solid #2d3942;
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 12px;
    }
    h1 {
      margin: 0;
      font-size: 18px;
      letter-spacing: 0;
    }
    .status {
      min-width: 96px;
      text-align: center;
      padding: 8px 10px;
      border-radius: 8px;
      background: #1f2a31;
      color: #bde4ff;
      font-weight: 700;
    }
    main {
      width: min(980px, 100%);
      margin: 0 auto;
      padding: 14px;
      display: grid;
      gap: 14px;
    }
    .camera {
      position: relative;
      width: 100%;
      aspect-ratio: 4 / 3;
      max-height: 66vh;
      overflow: hidden;
      border: 1px solid #2d3942;
      border-radius: 8px;
      background: #06080a;
    }
    video, canvas {
      position: absolute;
      inset: 0;
      width: 100%;
      height: 100%;
      object-fit: cover;
      transform: scaleX(-1);
    }
    .panel {
      display: grid;
      grid-template-columns: repeat(5, 1fr);
      gap: 10px;
    }
    button {
      border: 1px solid #40505b;
      border-radius: 8px;
      background: #1d272e;
      color: #f4f7f9;
      min-height: 48px;
      font-size: 15px;
      font-weight: 700;
    }
    button:active { background: #2e4858; }
    .stop { background: #5a1f24; border-color: #8e343c; }
    .note {
      color: #b8c5cc;
      font-size: 13px;
      line-height: 1.4;
    }
    footer {
      padding: 10px 14px 14px;
      color: #96a6af;
      text-align: center;
      font-size: 12px;
    }
    @media (max-width: 620px) {
      .panel { grid-template-columns: repeat(2, 1fr); }
      .stop { grid-column: span 2; }
    }
  </style>
</head>
<body>
  <header>
    <h1>Gesture Robot</h1>
    <div id="status" class="status">STOP</div>
  </header>

  <main>
    <div class="camera">
      <video id="video" autoplay playsinline muted></video>
      <canvas id="canvas"></canvas>
    </div>

    <div class="panel">
      <button onclick="sendCommand('forward')">1 Forward</button>
      <button onclick="sendCommand('back')">2 Back</button>
      <button onclick="sendCommand('left')">3 Left</button>
      <button onclick="sendCommand('right')">4 Right</button>
      <button class="stop" onclick="sendCommand('stop')">5 Stop</button>
    </div>

    <div class="note" id="note">
      Show 1, 2, 3, 4, or 5 fingers to the phone camera. If the camera does not start, your browser is blocking camera access on this HTTP ESP32 page; use the buttons or enable camera permission for this address.
    </div>
  </main>

  <footer>ESP32 AP: ESP32_GESTURE_CAR / 12345678</footer>

  <script src="https://cdn.jsdelivr.net/npm/@mediapipe/camera_utils/camera_utils.js"></script>
  <script src="https://cdn.jsdelivr.net/npm/@mediapipe/drawing_utils/drawing_utils.js"></script>
  <script src="https://cdn.jsdelivr.net/npm/@mediapipe/hands/hands.js"></script>
  <script>
    const video = document.getElementById('video');
    const canvas = document.getElementById('canvas');
    const ctx = canvas.getContext('2d');
    const statusBox = document.getElementById('status');
    const note = document.getElementById('note');

    let lastCommand = '';
    let lastSentAt = 0;
    let stableFingerCount = 0;
    let stableFrames = 0;

    const commands = {
      1: 'forward',
      2: 'back',
      3: 'left',
      4: 'right',
      5: 'stop'
    };

    function labelFor(command) {
      return {
        forward: 'FORWARD',
        back: 'BACK',
        left: 'LEFT',
        right: 'RIGHT',
        stop: 'STOP'
      }[command] || command.toUpperCase();
    }

    async function sendCommand(command) {
      const now = Date.now();
      if (command === lastCommand && now - lastSentAt < 350) return;
      lastCommand = command;
      lastSentAt = now;
      statusBox.textContent = labelFor(command);
      try {
        await fetch('/cmd?move=' + encodeURIComponent(command), { cache: 'no-store' });
      } catch (error) {
        note.textContent = 'Command failed. Check that the phone is still connected to the ESP32 Wi-Fi.';
      }
    }

    function countFingers(landmarks) {
      if (!landmarks) return 0;
      let fingers = 0;

      // Thumb: compare tip and joint horizontally. This page mirrors the video.
      if (landmarks[4].x < landmarks[3].x) fingers++;

      // Other fingers: fingertip above PIP joint means extended.
      if (landmarks[8].y < landmarks[6].y) fingers++;
      if (landmarks[12].y < landmarks[10].y) fingers++;
      if (landmarks[16].y < landmarks[14].y) fingers++;
      if (landmarks[20].y < landmarks[18].y) fingers++;
      return fingers;
    }

    function onResults(results) {
      canvas.width = video.videoWidth || canvas.clientWidth;
      canvas.height = video.videoHeight || canvas.clientHeight;
      ctx.save();
      ctx.clearRect(0, 0, canvas.width, canvas.height);

      if (results.multiHandLandmarks && results.multiHandLandmarks.length) {
        const hand = results.multiHandLandmarks[0];
        drawConnectors(ctx, hand, HAND_CONNECTIONS, { color: '#3cc7ff', lineWidth: 3 });
        drawLandmarks(ctx, hand, { color: '#ffffff', lineWidth: 1, radius: 3 });

        const fingers = countFingers(hand);
        if (fingers === stableFingerCount) {
          stableFrames++;
        } else {
          stableFingerCount = fingers;
          stableFrames = 1;
        }

        if (stableFrames >= 5 && commands[fingers]) {
          sendCommand(commands[fingers]);
        }
      }
      ctx.restore();
    }

    async function startCamera() {
      if (!window.isSecureContext) {
        note.textContent = 'Camera blocked: mobile browsers usually require HTTPS for camera. ESP32 pages are HTTP, so gesture camera may not open here.';
        return;
      }

      if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
        note.textContent = 'Camera API unavailable in this browser for this page. Try Chrome, or use manual buttons.';
        return;
      }

      if (!window.Hands || !window.Camera) {
        note.textContent = 'Gesture library did not load. The phone needs internet access to load MediaPipe, or use manual buttons.';
        return;
      }

      const hands = new Hands({
        locateFile: file => 'https://cdn.jsdelivr.net/npm/@mediapipe/hands/' + file
      });
      hands.setOptions({
        maxNumHands: 1,
        modelComplexity: 0,
        minDetectionConfidence: 0.65,
        minTrackingConfidence: 0.65
      });
      hands.onResults(onResults);

      try {
        const camera = new Camera(video, {
          onFrame: async () => {
            await hands.send({ image: video });
          },
          width: 640,
          height: 480,
          facingMode: 'user'
        });
        await camera.start();
        note.textContent = 'Gesture control active.';
      } catch (error) {
        note.textContent = 'Camera error: ' + error.name + '. Allow camera permission, but if this is HTTP from ESP32 the browser may still block it.';
      }
    }

    sendCommand('stop');
    startCamera();
  </script>
</body>
</html>
)rawliteral";

void setMotorSpeed(int speedValue) {
  motorSpeed = constrain(speedValue, 0, 255);
  ledcWrite(EA, motorSpeed);
  ledcWrite(EB, motorSpeed);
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

void handleCommand() {
  String move = server.arg("move");

  if (move == "forward") {
    forward();
  } else if (move == "back") {
    back();
  } else if (move == "left") {
    left();
  } else if (move == "right") {
    right();
  } else {
    stopCar();
    move = "stop";
  }

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", move);
}

void handleSpeed() {
  if (server.hasArg("value")) {
    setMotorSpeed(server.arg("value").toInt());
  }
  server.send(200, "text/plain", String(motorSpeed));
}

void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  ledcAttach(EA, PWM_FREQ, PWM_RESOLUTION);
  ledcAttach(EB, PWM_FREQ, PWM_RESOLUTION);
  setMotorSpeed(motorSpeed);
  stopCar();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println();
  Serial.print("Connect to Wi-Fi: ");
  Serial.println(AP_SSID);
  Serial.print("Password: ");
  Serial.println(AP_PASSWORD);
  Serial.print("Open: http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", []() {
    server.send_P(200, "text/html", PAGE_HTML);
  });
  server.on("/cmd", handleCommand);
  server.on("/speed", handleSpeed);
  server.begin();
}

void loop() {
  server.handleClient();
}
