#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

const char *ssid = "iPhone de Saul";
const char *password = "Saul1236";

WebServer server(80);

// --- AJUSTES DE SENSIBILIDAD ---
const int umbralTouch = 60; // Subimos a 60 para que el LED detecte súper fácil
String ultimoEvento = "NONE";

long tPresionado = 0;
long tUltimoToque = 0;
int conteoToques = 0;

void manejarLogicaTouch(int pin, String prefijo) {
  int valor = touchRead(pin);
  
  // Si quieres ver los valores en tiempo real, quita las barras de abajo:
  // Serial.println(valor); 

  if (valor < umbralTouch) {
    if (tPresionado == 0) tPresionado = millis();
    
    // SOSTENIDO: Ahora necesitas mantenerlo 800ms (más tiempo para no fallar)
    if (millis() - tPresionado > 800) {
        ultimoEvento = prefijo + "_SOSTENIDO";
    }
  } else {
    if (tPresionado > 0) {
      long duracion = millis() - tPresionado;
      
      // Si el toque fue menor a 400ms (más margen que antes)
      if (duracion < 400) { 
        conteoToques++;
        tUltimoToque = millis();
      }
      tPresionado = 0;
    }
  }

  // DOBLE TOQUE: Tienes 450ms para hacer el segundo toque (antes eran 300ms)[cite: 1]
  if (conteoToques > 0 && (millis() - tUltimoToque > 450)) {
    if (conteoToques >= 2) ultimoEvento = prefijo + "_DOBLE";
    else ultimoEvento = prefijo + "_SIMPLE";
    conteoToques = 0;
  }
}

// ... El resto del código handleRoot y handleStatus se mantiene igual ...

void handleStatus() {
  server.send(200, "text/plain", ultimoEvento);
  if (ultimoEvento != "NONE") ultimoEvento = "NONE"; 
}

void handleRoot() {
  // (Aquí va el mismo HTML/JS que ya tienes, no necesita cambios)
  // Pero asegúrate de que el fetch en JS siga consultando /status cada 100ms[cite: 1]
  String html = R"rawterm(
  <!DOCTYPE html>
  <html>
  <head>
    <meta charset="UTF-8">
    <title>ESP32 Touch Game</title>
    <style>
      body { text-align: center; font-family: sans-serif; background: #1a1a1a; color: white; margin: 0; }
      canvas { background: #333; border: 4px solid #555; display: block; margin: 20px auto; }
    </style>
  </head>
  <body>
    <h1>Touch Survivor</h1>
    <canvas id="gameCanvas" width="600" height="250"></canvas>
    <script>
      const canvas = document.getElementById('gameCanvas');
      const ctx = canvas.getContext('2d');
      let gameActive = false; let isGameOver = false; let countdown = 3; let score = 0;
      let player = { x: 50, y: 200, w: 30, h: 30, color: 'red', dy: 0, jump: false, shield: false };
      let obstacle = { x: 600, y: 200, w: 20, h: 30, speed: 5 };

      function startCountdown() {
        let timer = setInterval(() => {
          countdown--;
          if (countdown <= 0) { clearInterval(timer); gameActive = true; }
        }, 1000);
      }

      async function checkTouch() {
        if (isGameOver) return;
        try {
          let res = await fetch('/status');
          let data = await res.text();
          if (data !== "NONE") {
            if (data === "P4_SIMPLE" && !player.jump) { player.dy = -12; player.jump = true; }
            if (data === "P4_DOBLE") { player.x += 60; setTimeout(() => player.x -= 60, 150); }
            if (data === "P4_SOSTENIDO") { 
              player.shield = true; player.color = 'cyan';
              setTimeout(() => { player.shield = false; player.color = 'red'; }, 1000);
            }
          }
        } catch (e) {}
      }

      function update() {
        if (isGameOver) return;
        ctx.clearRect(0, 0, canvas.width, canvas.height);
        if (!gameActive) {
          ctx.fillStyle = "white"; ctx.font = "40px Arial";
          ctx.fillText(countdown, 290, 125);
        } else {
          player.y += player.dy;
          if (player.y < 200) player.dy += 0.6; else { player.y = 200; player.dy = 0; player.jump = false; }
          obstacle.x -= obstacle.speed;
          if (obstacle.x < -20) { obstacle.x = 600; obstacle.speed += 0.2; score++; }
          if (player.x < obstacle.x + obstacle.w && player.x + player.w > obstacle.x &&
              player.y < obstacle.y + obstacle.h && player.y + player.h > obstacle.y) {
            if (!player.shield && !isGameOver) {
              isGameOver = true; alert("Puntaje: " + score); location.reload();
            }
          }
          ctx.fillStyle = "orange"; ctx.fillRect(obstacle.x, obstacle.y, obstacle.w, obstacle.h);
        }
        ctx.fillStyle = player.color; ctx.fillRect(player.x, player.y, player.w, player.h);
        requestAnimationFrame(update);
      }
      setInterval(checkTouch, 50);
      startCountdown();
      update();
    </script>
  </body>
  </html>)rawterm";
  server.send(200, "text/html", html);
}

void setup() {
  setCpuFrequencyMhz(240); // Máxima potencia de procesamiento
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  
  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
  Serial.println(WiFi.localIP());
}

void loop() {
  server.handleClient();
  manejarLogicaTouch(4, "P4"); // Sigue en el Pin 4[cite: 1]
}