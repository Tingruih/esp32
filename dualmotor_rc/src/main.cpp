#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

constexpr char AP_SSID[] = "DualMotorRC";
constexpr char AP_PASSWORD[] = "12345678";

constexpr uint8_t LEFT_IA_PIN = 26;
constexpr uint8_t LEFT_IB_PIN = 27;
constexpr uint8_t RIGHT_IA_PIN = 14;
constexpr uint8_t RIGHT_IB_PIN = 25;

constexpr bool INVERT_LEFT_MOTOR = false;
constexpr bool INVERT_RIGHT_MOTOR = true;

WebServer server(80);
const char *currentMotion = "stop";

void driveMotor(uint8_t iaPin, uint8_t ibPin, int8_t direction, bool inverted) {
  if (inverted) {
    direction = -direction;
  }

  if (direction > 0) {
    digitalWrite(iaPin, HIGH);
    digitalWrite(ibPin, LOW);
  } else if (direction < 0) {
    digitalWrite(iaPin, LOW);
    digitalWrite(ibPin, HIGH);
  } else {
    digitalWrite(iaPin, LOW);
    digitalWrite(ibPin, LOW);
  }
}

void drive(int8_t leftDirection, int8_t rightDirection, const char *motion) {
  driveMotor(LEFT_IA_PIN, LEFT_IB_PIN, leftDirection, INVERT_LEFT_MOTOR);
  driveMotor(RIGHT_IA_PIN, RIGHT_IB_PIN, rightDirection, INVERT_RIGHT_MOTOR);
  currentMotion = motion;
}

void stopMotors() {
  drive(0, 0, "stop");
}

void moveForward() {
  drive(1, 1, "forward");
}

void turnLeft() {
  drive(-1, 1, "left");
}

void turnRight() {
  drive(1, -1, "right");
}

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
  <title>DualMotorRC</title>
  <style>
    :root {
      color-scheme: dark;
      font-family: system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      background: #111318;
      color: #f7f8fb;
    }

    * {
      box-sizing: border-box;
    }

    body {
      min-height: 100vh;
      margin: 0;
      display: grid;
      place-items: center;
      background:
        radial-gradient(circle at 50% 0%, rgba(89, 167, 255, 0.18), transparent 34rem),
        #111318;
      overscroll-behavior: none;
      touch-action: none;
      user-select: none;
    }

    main {
      width: min(92vw, 28rem);
      display: grid;
      gap: 1.25rem;
    }

    h1 {
      margin: 0;
      text-align: center;
      font-size: clamp(1.6rem, 7vw, 2.7rem);
      font-weight: 800;
      letter-spacing: 0;
    }

    .status {
      min-height: 2.25rem;
      display: grid;
      place-items: center;
      border: 1px solid rgba(255, 255, 255, 0.14);
      border-radius: 0.5rem;
      background: rgba(255, 255, 255, 0.06);
      font-size: 1rem;
      font-weight: 700;
      text-transform: uppercase;
    }

    .pad {
      display: grid;
      grid-template-columns: repeat(3, minmax(0, 1fr));
      grid-template-rows: repeat(3, minmax(5.2rem, 1fr));
      gap: 0.8rem;
    }

    button {
      min-width: 0;
      border: 0;
      border-radius: 0.5rem;
      background: #f5f7fb;
      color: #111318;
      box-shadow: 0 0.8rem 1.8rem rgba(0, 0, 0, 0.26);
      font-size: clamp(2.25rem, 12vw, 4.5rem);
      font-weight: 900;
      line-height: 1;
      cursor: pointer;
      -webkit-tap-highlight-color: transparent;
      transition: transform 120ms ease, background 120ms ease;
    }

    button:active,
    button.is-active {
      transform: translateY(0.18rem) scale(0.98);
      background: #7ee787;
    }

    button:focus-visible {
      outline: 0.2rem solid #59a7ff;
      outline-offset: 0.2rem;
    }

    .forward {
      grid-column: 2;
      grid-row: 1;
    }

    .left {
      grid-column: 1;
      grid-row: 2;
    }

    .stop {
      grid-column: 2;
      grid-row: 2;
      background: #ff6b6b;
      color: #fff;
      font-size: clamp(1.5rem, 7vw, 2.6rem);
    }

    .right {
      grid-column: 3;
      grid-row: 2;
    }
  </style>
</head>
<body>
  <main>
    <h1>DualMotorRC</h1>
    <div class="status" id="status">Stop</div>
    <div class="pad" aria-label="Motor controls">
      <button class="forward" data-dir="forward" aria-label="Forward">&#9650;</button>
      <button class="left" data-dir="left" aria-label="Left">&#9664;</button>
      <button class="stop" data-dir="stop" aria-label="Stop">STOP</button>
      <button class="right" data-dir="right" aria-label="Right">&#9654;</button>
    </div>
  </main>
  <script>
    const statusEl = document.querySelector('#status');
    const buttons = Array.from(document.querySelectorAll('[data-dir]'));
    const keyMap = new Map([
      ['ArrowUp', 'forward'],
      ['ArrowLeft', 'left'],
      ['ArrowRight', 'right'],
      [' ', 'stop'],
      ['Spacebar', 'stop']
    ]);
    let activeDirection = 'stop';

    async function sendCommand(direction) {
      activeDirection = direction;
      buttons.forEach((button) => {
        button.classList.toggle('is-active', button.dataset.dir === direction && direction !== 'stop');
      });

      statusEl.textContent = direction;

      try {
        const response = await fetch('/cmd?dir=' + encodeURIComponent(direction), { cache: 'no-store' });
        if (!response.ok) {
          statusEl.textContent = 'error';
        }
      } catch (error) {
        statusEl.textContent = 'offline';
      }
    }

    buttons.forEach((button) => {
      const direction = button.dataset.dir;

      button.addEventListener('pointerdown', (event) => {
        event.preventDefault();
        button.setPointerCapture(event.pointerId);
        sendCommand(direction);
      });

      button.addEventListener('pointerup', (event) => {
        event.preventDefault();
        if (direction !== 'stop') {
          sendCommand('stop');
        }
      });

      button.addEventListener('pointercancel', () => sendCommand('stop'));
      button.addEventListener('lostpointercapture', () => {
        if (activeDirection === direction && direction !== 'stop') {
          sendCommand('stop');
        }
      });
    });

    document.addEventListener('keydown', (event) => {
      const direction = keyMap.get(event.key);
      if (!direction || activeDirection === direction) {
        return;
      }
      event.preventDefault();
      sendCommand(direction);
    });

    document.addEventListener('keyup', (event) => {
      if (keyMap.has(event.key) && activeDirection !== 'stop') {
        event.preventDefault();
        sendCommand('stop');
      }
    });
  </script>
</body>
</html>
)rawliteral";

void sendJsonState() {
  String body = "{\"state\":\"";
  body += currentMotion;
  body += "\"}";
  server.send(200, "application/json", body);
}

void handleCommand() {
  const String direction = server.arg("dir");

  if (direction == "forward") {
    moveForward();
  } else if (direction == "left") {
    turnLeft();
  } else if (direction == "right") {
    turnRight();
  } else if (direction == "stop" || direction.length() == 0) {
    stopMotors();
  } else {
    server.send(400, "application/json", "{\"error\":\"unknown direction\"}");
    return;
  }

  sendJsonState();
}

void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

void setup() {
  pinMode(LEFT_IA_PIN, OUTPUT);
  pinMode(LEFT_IB_PIN, OUTPUT);
  pinMode(RIGHT_IA_PIN, OUTPUT);
  pinMode(RIGHT_IB_PIN, OUTPUT);
  stopMotors();

  Serial.begin(115200);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/cmd", HTTP_GET, handleCommand);
  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println();
  Serial.print("WiFi SSID: ");
  Serial.println(AP_SSID);
  Serial.print("WiFi password: ");
  Serial.println(AP_PASSWORD);
  Serial.print("Open http://");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  server.handleClient();
}