/*
Se eligió Arduino Mega por su facilidad de escalar mucho la cantidad de asientos con multiplexores sin
depender de otra unidad central de recolección.
 */

#include <Wire.h>
#include <RTClib.h>

const int NUM_ASIENTOS = 4;

// Pines dedicados (DT, SCK) para cada una de las 4 placas HX711 independientes
const uint8_t PIN_DT[NUM_ASIENTOS]  = {22, 24, 26, 28};
const uint8_t PIN_SCK[NUM_ASIENTOS] = {23, 25, 27, 29};

const float ESCALA_HX711_50KG = 420.0; // Wokwi (50kg): 21000 cuentas / 50 kg = 420 (No sé por qué se tiene que hacer esto pero se tiene que configurar xd)
const float UMBRAL_PESO_KG    = 15.0;  // Ignora mochilas/objetos < 15 kg

const unsigned long DT_MS       = 1000; // Detecta muestras cada: 1 segundo
const unsigned long DEBOUNCE_MS = 5000; // Exige 5s continuos para confirmar cambio

RTC_DS1307 rtc;

struct PlacaAsiento {
  float hist[3];        
  int histIdx;
  float pesoKg;   
  bool estadoConfirmado;
  bool ultimoEstadoCrudo;
  unsigned long tiempoCambio;
  float segOcupadoAcum;
};

PlacaAsiento placas[NUM_ASIENTOS];
unsigned long ultimoMuestreoMs = 0;
unsigned long muestraIndex = 0;

// Control de modo de operacion (arranca en MANUAL por defecto)
bool modoAutoTrafico = false;
unsigned long autoTick = 0;

float mediana3(float a, float b, float c) {
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}


long leerMuestraHX711(uint8_t pinDT, uint8_t pinSCK) {
  digitalWrite(pinSCK, HIGH);
  delayMicroseconds(80);
  digitalWrite(pinSCK, LOW);
  delay(15);

  unsigned long tInicio = millis();
  while (digitalRead(pinDT) == HIGH) {
    if (millis() - tInicio > 120) {
      return -1;
    }
  }

  long valor = 0;
  noInterrupts();
  for (int i = 0; i < 24; i++) {
    digitalWrite(pinSCK, HIGH);
    delayMicroseconds(2);
    valor = (valor << 1) | (digitalRead(pinDT) == HIGH ? 1L : 0L);
    digitalWrite(pinSCK, LOW);
    delayMicroseconds(2);
  }
  digitalWrite(pinSCK, HIGH);
  delayMicroseconds(2);
  digitalWrite(pinSCK, LOW);
  interrupts();

  if (valor & 0x800000L) {
    valor |= 0xFF000000L;
  }
  return valor;
}

// Escenario AUTO realista (ciclo de 6 minutos):
// Incluye personas (>= 15 kg), mochilas (< 15 kg) y pausas breves (< 5 s)
float simularPesoAuto(int k, unsigned long tick) {
  unsigned long t = tick % 360;
  float microRuido = ((int)((tick * 7 + k * 13) % 5) - 2) * 0.1; // +-0.2 kg
  float base = 0.0;

  if (k == 0) {
    // S1: lector constante con 2 pausas breves de 3 s (t=60..62 y t=250..252) filtradas por debounce
    if ((t >= 4 && t <= 59) || (t >= 63 && t <= 165)) {
      base = 46.5;
    } else if ((t >= 200 && t <= 249) || (t >= 253 && t <= 348)) {
      base = 42.0;
    }
  } else if (k == 1) {
    // S2: mochila de 7.5 kg (t=15..45, ignorada por umbral) + 2 sesiones de estudio
    if (t >= 15 && t <= 45) {
      base = 7.5;
    } else if (t >= 46 && t <= 155) {
      base = 48.2;
    } else if (t >= 220 && t <= 330) {
      base = 38.4;
    }
  } else if (k == 2) {
    // S3: sesiones intermitentes + mochilas breves (< 15 kg, ignoradas)
    if (t >= 30 && t <= 115) {
      base = 34.8;
    } else if (t >= 130 && t <= 155) {
      base = 9.2;
    } else if (t >= 175 && t <= 285) {
      base = 44.1;
    } else if (t >= 305 && t <= 325) {
      base = 6.4;
    }
  } else if (k == 3) {
    // S4: solo en picos de afluencia (contraste claro en Simpson y area entre curvas)
    if (t >= 65 && t <= 140) {
      base = 49.0;
    } else if (t >= 240 && t <= 310) {
      base = 31.6;
    }
  }

  if (base <= 0.0) return 0.0;
  float resultado = base + microRuido;
  if (resultado < 0.0) resultado = 0.0;
  if (resultado > 50.0) resultado = 50.0;
  return resultado;
}

void revisarComandosSerial() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toUpperCase();
    if (cmd == "AUTO") {
      modoAutoTrafico = true;
      autoTick = 0;
      Serial.println("# MODO AUTO ACTIVADO: Simulando trafico realista en los 4 asientos.");
    } else if (cmd == "MANUAL") {
      modoAutoTrafico = false;
      Serial.println("# MODO MANUAL ACTIVADO: Leyendo en vivo las 4 placas HX711.");
    }
  }
}

void imprimirTimestampRTC() {
  DateTime now = rtc.now();
  char buf[20];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute(), now.second());
  Serial.print(buf);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();

  if (!rtc.begin()) {
    Serial.println("# ERROR: No se detecto el modulo RTC DS1307.");
  }

  unsigned long ahora = millis();
  for (int k = 0; k < NUM_ASIENTOS; k++) {
    pinMode(PIN_DT[k], INPUT);
    pinMode(PIN_SCK[k], OUTPUT);
    digitalWrite(PIN_SCK[k], LOW);

    placas[k].hist[0] = 0.0;
    placas[k].hist[1] = 0.0;
    placas[k].hist[2] = 0.0;
    placas[k].histIdx = 0;
    placas[k].pesoKg = 0.0;
    placas[k].estadoConfirmado = false;
    placas[k].ultimoEstadoCrudo = false;
    placas[k].tiempoCambio = ahora;
    placas[k].segOcupadoAcum = 0.0;
  }

  Serial.println("# Modo actual ACTIVADO: MANUAL. Escribe AUTO o MANUAL para cambiar de modo.");
  Serial.println("muestra,timestamp_rtc,t_seg,dt_seg,p1_kg,p2_kg,p3_kg,p4_kg,s1,s2,s3,s4,S_total,libres");
  ultimoMuestreoMs = ahora;
}

void loop() {
  revisarComandosSerial();
  unsigned long ahora = millis();

  if (ahora - ultimoMuestreoMs >= DT_MS) {
    float dtSeg = (ahora - ultimoMuestreoMs) / 1000.0;
    ultimoMuestreoMs = ahora;
    muestraIndex++;
    if (modoAutoTrafico) {
      autoTick++;
    }

    int totalOcupados = 0;

    for (int k = 0; k < NUM_ASIENTOS; k++) {
      if (!modoAutoTrafico) {
        long crudo = leerMuestraHX711(PIN_DT[k], PIN_SCK[k]);
        if (crudo >= 0 && crudo <= 22000) {
          float nuevaLecturaKg = crudo / ESCALA_HX711_50KG;
          placas[k].hist[placas[k].histIdx] = nuevaLecturaKg;
          placas[k].histIdx = (placas[k].histIdx + 1) % 3;
          placas[k].pesoKg = mediana3(placas[k].hist[0], placas[k].hist[1], placas[k].hist[2]);
        }
      } else {
        placas[k].pesoKg = simularPesoAuto(k, autoTick);
      }

      bool crudoOcupado = (placas[k].pesoKg >= UMBRAL_PESO_KG);
      if (crudoOcupado != placas[k].ultimoEstadoCrudo) {
        placas[k].ultimoEstadoCrudo = crudoOcupado;
        placas[k].tiempoCambio = ahora;
      }

      if ((ahora - placas[k].tiempoCambio) >= DEBOUNCE_MS) {
        placas[k].estadoConfirmado = crudoOcupado;
      }

      if (placas[k].estadoConfirmado) {
        placas[k].segOcupadoAcum += dtSeg;
        totalOcupados++;
      }
    }

    Serial.print(muestraIndex);
    Serial.print(",");
    imprimirTimestampRTC();
    Serial.print(",");
    Serial.print(muestraIndex * (DT_MS / 1000.0), 1);
    Serial.print(",");
    Serial.print(dtSeg, 2);

    for (int k = 0; k < NUM_ASIENTOS; k++) {
      Serial.print(",");
      Serial.print(placas[k].pesoKg, 1);
    }
    for (int k = 0; k < NUM_ASIENTOS; k++) {
      Serial.print(",");
      Serial.print(placas[k].estadoConfirmado ? 1 : 0);
    }

    Serial.print(",");
    Serial.print(totalOcupados);
    Serial.print(",");
    Serial.println(NUM_ASIENTOS - totalOcupados);
  }
}
