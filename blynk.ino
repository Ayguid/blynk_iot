// ********************************************************************
// PROYECTO: Control multi‑salida con entradas unificadas (corregido)
// VERSIÓN FINAL: detecta solo flanco de presionado, intervalo 200ms
//
// ==================== ARQUITECTURA GENERAL ====================
// Este código separa claramente los ACTUADORES (salidas) y las
// ENTRADAS (botones físicos, sensores). Todo es escalable mediante
// tablas de configuración (virtualPins[] y dataSources[]).
//
// - ACTUADORES: definidos en virtualPins[]. Cada uno tiene:
//     * virtualPin (V1, V2, ...) para control desde Blynk.
//     * physicalPins[3]: array de hasta 3 pines físicos del Arduino.
//         - Actuadores simples (ON/OFF, PWM): usan physicalPins[0],
//           los restantes son -1.
//         - Actuadores RGB: usan physicalPins[0]=R, [1]=G, [2]=B.
//         - Si no hay pin físico (ej. terminal de texto): {-1,-1,-1}.
//     * tipo de dato (VPT_BOOLEAN, VPT_INTEGER, etc.).
//     * handler: función que escribe en los pines físicos.
//   Los comandos desde la nube llegan a BLYNK_WRITE_DEFAULT() que
//   busca el actuador correspondiente y ejecuta su handler.
//
// - ENTRADAS (botones y sensores): definidas en dataSources[]. Cada una tiene:
//     * physicalPin (pin del Arduino donde se lee).
//     * virtualPin (pin virtual de Blynk donde se enviará el valor).
//     * tipo de fuente (SRC_DIGITAL_FLANK para botones, SRC_XXX_PERIODIC para sensores).
//     * intervalo de lectura en milisegundos.
//     * función lectora (readDigital, readAnalog, readLM35, etc.).
//   Un único callback (dataSourceTimerCallback) procesa todas las entradas.
//   Para botones:
//       - Se detecta flanco descendente (cuando se presiona a tierra).
//       - Solo se actúa en ese flanco, ignorando el rebote y el flanco de soltado.
//       - Se invierte el estado del actuador asociado (mismo virtualPin),
//         se actualiza físicamente y se notifica a Blynk.
//   Para sensores periódicos:
//       - Se lee cada cierto intervalo y se envía el valor a la nube.
//
// ==================== COMPORTAMIENTO ACTUAL (NUEVO) ====================
// * LOS BOTONES FÍSICOS SIEMPRE CAMBIAN SU SALIDA LOCALmente,
//   incluso sin internet. (La lógica de flanco está en el callback).
// * Si hay internet, el cambio local se notifica a Blynk (virtualWrite).
// * Cuando se restablece la conexión (o se reinicia la placa), el HARDWARE
//   LOCAL es la fuente de verdad: se ENVÍA el estado actual de los actuadores
//   a la nube mediante Blynk.virtualWrite(). Por tanto, los cambios hechos
//   sin conexión se reflejan en la nube al reconectar (no se pierden).
// * No se usa EEPROM; tras un reinicio la placa arranca con los estados
//   iniciales (falses) y al conectar, esos valores se suben a la nube.
// * Los sensores se envían periódicamente sin esperar sincronización.
// * Se han añadido dos botones PWM en pines 6 (subir) y 7 (bajar) que ajustan
//   el brillo del LED en pin 3 (V3). Actúan mientras se mantienen presionados.
// * INCLUYE LED RGB controlable como un único actuador (V6) con ColorPicker.
//   Se pueden agregar más LEDs RGB simplemente añadiendo filas en virtualPins[].
//
// ==================== CÓMO AÑADIR UN NUEVO ACTUADOR ====================
// 1. En la tabla virtualPins[], agrega una nueva línea:
//      { Vx, {pinFísico, -1, -1}, tipo, handler }
//    Ejemplo: { V5, {4, -1, -1}, VPT_BOOLEAN, handlerOnOff }  (un relé en pin4).
//    Los tipos posibles: VPT_BOOLEAN, VPT_INTEGER, VPT_FLOAT, VPT_STRING, VPT_RGB.
// 2. Si necesitas un comportamiento especial, crea un nuevo handler similar a
//    handlerOnOff o handlerPWM o handlerRGB (para LED RGB).
// 3. En la app de Blynk, crea un widget vinculado al pin virtual Vx.
// 4. No necesitas modificar nada más: el setup() inicializa los pines
//    automáticamente recorriendo physicalPins[].
//
// ==================== CÓMO AÑADIR UN NUEVO LED RGB ====================
// 1. Conecta los tres canales (R, G, B) a pines PWM del Arduino.
// 2. En la tabla virtualPins[], agrega:
//      { V7, {pinR, pinG, pinB}, VPT_RGB, handlerRGB }
// 3. En la app de Blynk, crea un widget ColorPicker vinculado a V7.
// 4. No necesitas tocar el setup() ni los handlers: todo es automático.
//
// ==================== CÓMO AÑADIR UN NUEVO BOTÓN FÍSICO ====================
// 1. En la tabla dataSources[], agrega una línea:
//      { pinFísico, Vx, SRC_DIGITAL_FLANK, 200, readDigital }
//    Ejemplo: { 10, V3, SRC_DIGITAL_FLANK, 200, readDigital }
//    El intervalo 200ms es suficiente para eliminar rebotes.
// 2. Asegúrate de que el virtualPin (Vx) coincida con el actuador que quieras controlar.
// 3. El botón debe conectarse entre el pin y GND (sin resistencia externa,
//    porque usamos INPUT_PULLUP en el pin).
// 4. No necesitas tocar el callback ni el setup; el bucle creará automáticamente
//    un timer para este nuevo botón.
//
// ==================== CÓMO AÑADIR UN SENSOR PERIÓDICO ====================
// 1. Escribe una función lectora que devuelva String, siguiendo el prototipo
//    String miSensor(int pin) { ... return String(valor); }
// 2. En la tabla dataSources[], agrega una línea:
//      { pinFísico, Vx, SRC_DIGITAL_PERIODIC (o SRC_ANALOG_PERIODIC),
//        intervaloMs, miSensor }
//    Ejemplo para LM35: { A0, V5, SRC_ANALOG_PERIODIC, 2000, readLM35 }
// 3. En la app, crea un widget (Gauge, Label...) vinculado a V5.
// 4. El sensor se leerá cada intervalo y se subirá el valor a la nube.
//    No afecta a la lógica de botones ni actuadores.
//
// ==================== CÓMO AÑADIR LÓGICA LOCAL CON SENSORES ====================
// Si deseas que un sensor active localmente un actuador (por ejemplo, un relé
// quando la temperatura supere un umbral), puedes hacerlo dentro de la función
// lectora del sensor o, mejor, agregar un timer específico en setup().
// Ejemplo de timer independiente (no en dataSources[]):
//   timer.setInterval(2000L, []() {
//     float t = readLM35(A0).toFloat();
//     if (t > 30.0) {
//       // Activar relé en pin4 (actuador V5)
//       for (int i=0; i<numVirtualPins; i++)
//         if (virtualPins[i].virtualPin == V5)
//           virtualPins[i].handler(virtualPins[i].physicalPins, 1, 0.0f, "");
//     } else { ... apagar ... }
//   });
// También puedes enviar el valor a Blynk con Blynk.virtualWrite(V5, t).
//
// ==================== FUTURO: HARDWARE LOCAL COMO SOURCE OF TRUTH ====================
// Si en el futuro quieres que el hardware local prevalezca sobre la nube
// (es decir, que tras una caída de internet o un reinicio se mantengan los
// cambios locales), debes hacer DOS cosas:
//
// 1. CAMBIAR BLYNK_CONNECTED(): reemplazar syncVirtual() por virtualWrite().
//    En lugar de pedirle el estado a la nube, le enviamos el estado actual
//    del hardware para que la nube se adapte. (Ya implementado así.)
//
// 2. AÑADIR PERSISTENCIA CON EEPROM para que tras un reinicio se recuperen
//    los estados locales (sin depender de la nube).
//    Pasos:
//      - Incluir #include <EEPROM.h>
//      - En setup(), antes de Blynk.begin, leer desde EEPROM los estados
//        guardados y aplicarlos.
//      - Cada vez que se cambie un actuador (desde botón, sensor o app),
//        guardar ese estado en EEPROM.
//    Esto asegura que al encender la placa, los actuadores vuelvan al último
//    estado local conocido, incluso sin conexión a internet.
//    La implementación concreta se deja como ejercicio porque el código actual
//    no la incluye, pero aquí está la idea.
// ********************************************************************

#include "secrets.h"
#define BLYNK_PRINT Serial

#include <ESP8266_Lib.h>
#include <BlynkSimpleShieldEsp8266.h>

char ssid[32];
char pass[32];

#define EspSerial Serial1
#define ESP8266_BAUD 115200
ESP8266 wifi(&EspSerial);

// --- Salidas (actuadores simples) ---
#define PIN_LED1     13
#define PIN_LED2     12
#define PIN_LED_PWM  3
#define PIN_RELE     4
#define PIN_RGB_R 2
#define PIN_RGB_G 5
#define PIN_RGB_B 11

// ========== BOTONES FÍSICOS (pines) ==========
#define BTN_LED1     8
#define BTN_LED2     9
#define BTN_RELE     10
#define BTN_PWM_UP   6
#define BTN_PWM_DOWN 7
//
#define PWM_STEP     15 // 25

enum VPinType { VPT_BOOLEAN, VPT_INTEGER, VPT_FLOAT, VPT_STRING, VPT_RGB };

typedef void (*Handler)(const int pins[3], int intVal, float floatVal, String strVal);

struct VirtualPinConfig {
  int virtualPin;
  int physicalPins[3];
  VPinType type;
  Handler handler;
};

#define MAX_VIRTUAL_PINS 16
unsigned long actVal[MAX_VIRTUAL_PINS];          // Estado único para todos los actuadores

int idxOf(int virtualPin);

// --------------------------------------------------------------------
// Handlers (nombres cortos)
// --------------------------------------------------------------------
void onoff(const int pins[3], int intVal, float floatVal, String strVal) {
  if (pins[0] != -1) {
    digitalWrite(pins[0], intVal ? HIGH : LOW);
    Serial.print("[V] Digital pin ");
    Serial.print(pins[0]);
    Serial.print(" = ");
    Serial.println(intVal ? "ON" : "OFF");
  }
}

void pwm(const int pins[3], int intVal, float floatVal, String strVal) {
  if (pins[0] != -1) {
    analogWrite(pins[0], intVal);
    Serial.print("[V] PWM pin ");
    Serial.print(pins[0]);
    Serial.print(" = ");
    Serial.println(intVal);
  }
}

void text(const int pins[3], int intVal, float floatVal, String strVal) {
  Serial.print("[V] Texto recibido: ");
  Serial.println(strVal);
}

void rgb(const int pins[3], int intVal, float floatVal, String strVal) {
  byte r = (intVal >> 16) & 0xFF;
  byte g = (intVal >>  8) & 0xFF;
  byte b =  intVal        & 0xFF;
  if (pins[0] != -1) analogWrite(pins[0], r);
  if (pins[1] != -1) analogWrite(pins[1], g);
  if (pins[2] != -1) analogWrite(pins[2], b);
  Serial.print("[V] RGB -> R:");
  Serial.print(r);
  Serial.print(" G:");
  Serial.print(g);
  Serial.print(" B:");
  Serial.println(b);
}

// --------------------------------------------------------------------
// Tabla de actuadores
// --------------------------------------------------------------------
const VirtualPinConfig virtualPins[] = {
  { V1, {PIN_LED1,    -1, -1}, VPT_BOOLEAN, onoff },
  { V2, {PIN_LED2,    -1, -1}, VPT_BOOLEAN, onoff },
  { V3, {PIN_LED_PWM, -1, -1}, VPT_INTEGER, pwm   },
  { V4, {-1,          -1, -1}, VPT_STRING,  text  },
  { V5, {PIN_RELE,    -1, -1}, VPT_BOOLEAN, onoff },
  { V6, {PIN_RGB_R, PIN_RGB_G, PIN_RGB_B}, VPT_RGB, rgb },
};
const int numVirtualPins = sizeof(virtualPins) / sizeof(virtualPins[0]);
static_assert(numVirtualPins <= MAX_VIRTUAL_PINS, "Aumentar MAX_VIRTUAL_PINS");

int idxOf(int virtualPin) {
  for (int i = 0; i < numVirtualPins; i++)
    if (virtualPins[i].virtualPin == virtualPin) return i;
  return -1;
}

// Ejecuta el handler y actualiza el estado
void exec(int idx, int intVal, float floatVal, String strVal) {
  const VirtualPinConfig& cfg = virtualPins[idx];
  cfg.handler(cfg.physicalPins, intVal, floatVal, strVal);
  actVal[idx] = (unsigned long)intVal;
}

// ========== ENTRADAS (botones y sensores) ==========
enum SrcType { SRC_FLANK, SRC_PERIODIC, SRC_ANALOG };
typedef String (*Reader)(int pin);

struct SrcConfig {
  int physicalPin;
  int virtualPin;
  SrcType type;
  unsigned long interval;
  Reader reader;
};

String digRead(int pin) { return String(digitalRead(pin)); }
String anaRead(int pin) { return String(analogRead(pin)); }
String lm35(int pin) {
  int val = analogRead(pin);
  float temp = (val * 5.0 / 1023.0) * 100.0;
  return String(temp, 1);
}

#define MAX_SRC 16
int last[MAX_SRC];

const SrcConfig src[] = {
  { BTN_LED1,     V1, SRC_FLANK, 200, digRead },
  { BTN_LED2,     V2, SRC_FLANK, 200, digRead },
  { BTN_RELE,     V5, SRC_FLANK, 200, digRead },
  { BTN_PWM_UP,   V3, SRC_FLANK, 100, digRead },
  { BTN_PWM_DOWN, V3, SRC_FLANK, 100, digRead }
};
const int numSrc = sizeof(src) / sizeof(src[0]);
static_assert(numSrc <= MAX_SRC, "Aumentar MAX_SRC");

BlynkTimer timer;
int ids[MAX_SRC];

// --------------------------------------------------------------------
// Callback único para todas las entradas
// --------------------------------------------------------------------
void onTimer(void* ptr) {
  int idx = *(int*)ptr;
  const SrcConfig& cfg = src[idx];
  String raw = cfg.reader(cfg.physicalPin);
  bool send = false;
  int newVal = -1;

  switch (cfg.type) {
    case SRC_FLANK: {
      int cur = raw.toInt();
      // Botones PWM
      if (cfg.physicalPin == BTN_PWM_UP || cfg.physicalPin == BTN_PWM_DOWN) {
        int actIdx = idxOf(V3);
        if (actIdx != -1) {
          // Actuación local mientras presionado (cada ciclo)
          if (cur == LOW) {
            int step = (cfg.physicalPin == BTN_PWM_UP) ? PWM_STEP : -PWM_STEP;
            int newValPWM = constrain((int)actVal[actIdx] + step, 0, 255);
            if (newValPWM != (int)actVal[actIdx])
              exec(actIdx, newValPWM, 0.0f, "");
          }
          // Envío a Blynk solo en flanco ascendente (suelta)
          if (cur == HIGH && last[idx] == LOW) {
            newVal = (int)actVal[actIdx];
            send = true;
          }
        }
        last[idx] = cur;
      }
      // Botones normales (toggle)
      else {
        if (cur != last[idx]) {
          last[idx] = cur;
          if (cur == 0) {
            int actIdx = idxOf(cfg.virtualPin);
            if (actIdx != -1) {
              int newState = !(int)actVal[actIdx];
              exec(actIdx, newState, 0.0f, "");
              newVal = newState;
              send = true;
            }
          }
        }
      }
      break;
    }
    default:
      send = true;
      break;
  }

  if (send && Blynk.connected()) {
    if (cfg.type == SRC_FLANK) {
      Blynk.virtualWrite(cfg.virtualPin, newVal);
      Serial.print("[BOTÓN] ");
      if (cfg.physicalPin == BTN_PWM_UP || cfg.physicalPin == BTN_PWM_DOWN)
        Serial.print("PWM ");
      else
        Serial.print("Pin ");
      Serial.print(cfg.physicalPin);
      Serial.print(" → V");
      Serial.print(cfg.virtualPin);
      Serial.print(" = ");
      Serial.println(newVal);
    } else {
      if (raw.indexOf('.') != -1)
        Blynk.virtualWrite(cfg.virtualPin, raw.toFloat());
      else
        Blynk.virtualWrite(cfg.virtualPin, raw.toInt());
      Serial.print("[SENSOR] Pin ");
      Serial.print(cfg.physicalPin);
      Serial.print(" → V");
      Serial.print(cfg.virtualPin);
      Serial.print(" = ");
      Serial.println(raw);
    }
  }
}

// ========== SETUP ==========
void setup() {
  Serial.begin(9600);
  EspSerial.begin(ESP8266_BAUD);
  delay(10);
  strcpy(ssid, WIFI_SSID);
  strcpy(pass, WIFI_PASSWORD);

  for (int i = 0; i < MAX_VIRTUAL_PINS; i++) actVal[i] = 0;

  // Configurar pines de salida a partir de virtualPins[]
  for (int i = 0; i < numVirtualPins; i++) {
    for (int j = 0; j < 3; j++) {
      int pin = virtualPins[i].physicalPins[j];
      if (pin != -1) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
      }
    }
  }

  for (int i = 0; i < numSrc; i++) {
    const SrcConfig& cfg = src[i];
    if (cfg.type == SRC_FLANK || cfg.type == SRC_PERIODIC)
      pinMode(cfg.physicalPin, INPUT_PULLUP);
    if (cfg.type == SRC_FLANK) {
      String init = cfg.reader(cfg.physicalPin);
      last[i] = init.toInt();
    }
  }

  for (int i = 0; i < numSrc; i++) {
    ids[i] = i;
    timer.setInterval(src[i].interval, onTimer, (void*)&ids[i]);
  }

  Blynk.begin(BLYNK_AUTH_TOKEN, wifi, ssid, pass);
}

// --------------------------------------------------------------------
// Comandos desde la nube
// --------------------------------------------------------------------
BLYNK_WRITE_DEFAULT() {
  int vpin = request.pin;
  for (int i = 0; i < numVirtualPins; i++) {
    if (virtualPins[i].virtualPin == vpin) {
      const VirtualPinConfig& cfg = virtualPins[i];
      switch (cfg.type) {
        case VPT_BOOLEAN: {
          String s = param.asStr();
          exec(i, (s == "1" || s.equalsIgnoreCase("true")) ? 1 : 0, 0.0f, "");
          break;
        }
        case VPT_INTEGER:
          exec(i, param.asInt(), 0.0f, "");
          break;
        case VPT_FLOAT:
          exec(i, (int)param.asFloat(), param.asFloat(), "");
          break;
        case VPT_STRING:
          exec(i, 0, 0.0f, param.asStr());
          break;
        case VPT_RGB: {
          int r = param[0].asInt();
          int g = param[1].asInt();
          int b = param[2].asInt();
          int color = ((long)r << 16) | ((long)g << 8) | b;
          exec(i, color, 0.0f, "");
          break;
        }
      }
      break;
    }
  }
}

// --------------------------------------------------------------------
// Sincronización al conectar (hardware local actualiza la nube)
// --------------------------------------------------------------------
BLYNK_CONNECTED() {
  for (int i = 0; i < numVirtualPins; i++) {
    if (virtualPins[i].type == VPT_RGB) {
      unsigned long col = actVal[i];
      byte r = (col >> 16) & 0xFF;
      byte g = (col >> 8) & 0xFF;
      byte b = col & 0xFF;
      Blynk.virtualWrite(virtualPins[i].virtualPin, r, g, b);
    } else {
      Blynk.virtualWrite(virtualPins[i].virtualPin, (int)actVal[i]);
    }
  }
  Serial.println("Conectado a Blynk. Estados locales enviados a la nube (source of truth).");
}

void loop() {
  Blynk.run();
  timer.run();
}