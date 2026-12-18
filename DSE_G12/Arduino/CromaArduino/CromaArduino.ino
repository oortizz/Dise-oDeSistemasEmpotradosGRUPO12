#include <Wire.h>
#include <Adafruit_TCS34725.h>
#include <LiquidCrystal.h>
#include <math.h>

// =====================================================
// CONFIGURACION DE PINES
// =====================================================

// LED RGB de catodo comun
const int PIN_ROJO = 9;
const int PIN_VERDE = 10;
const int PIN_AZUL = 6;

// Boton
const int PIN_BOTON = 7;

// LCD 1602
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// Sensor TCS34725
Adafruit_TCS34725 sensor(
  TCS34725_INTEGRATIONTIME_50MS,
  TCS34725_GAIN_4X
);

// =====================================================
// CONFIGURACION GENERAL
// =====================================================

const int NUM_COLORES = 5;
const int NUM_COLORES_PALETA = 4;

const unsigned long INTERVALO_LECTURA = 300;
const unsigned long INTERVALO_PALETA = 1500;
const unsigned long ANTIRREBOTE = 50;

const float EXPONENTE_PESO = 4.0;
const float DISTANCIA_EXACTA = 0.0001;
const float UMBRAL_SENAL = 3.0;

// Fondo de la ultima calibracion
const float FONDO_R = 30;
const float FONDO_G = 51;
const float FONDO_B = 46;

// =====================================================
// REFERENCIAS DE CALIBRACION
// =====================================================

const float referencias[NUM_COLORES][3] = {
  {6, 1, 2},       // Rojo
  {5, 24, 14},     // Verde
  {4, 37, 74},     // Azul
  {37, 37, 15},    // Amarillo
  {32, 13, 8}      // Naranja
};

// Colores RGB correspondientes a las referencias
const int coloresLED[NUM_COLORES][3] = {
  {255, 0, 0},       // Rojo
  {0, 255, 0},       // Verde
  {0, 0, 255},       // Azul
  {255, 255, 0},     // Amarillo
  {255, 165, 0}      // Naranja
};

// =====================================================
// VARIABLES DEL PROYECTO
// =====================================================

// Color base capturado
int colorBaseR = 0;
int colorBaseG = 0;
int colorBaseB = 0;

// Colores de la paleta
int paleta[NUM_COLORES_PALETA][3];

// Modos:
// 0 = Capturar color
// 1 = Monocromatica
// 2 = Complementaria
// 3 = Analoga
// 4 = Triadica

int modoActual = 0;
int indicePaleta = 0;

// Temporizadores
unsigned long ultimaLectura = 0;
unsigned long ultimoCambioPaleta = 0;

// Control del boton
bool estadoBotonAnterior = HIGH;
bool lecturaBotonAnterior = HIGH;
unsigned long ultimoCambioBoton = 0;

// =====================================================
// ESTRUCTURA HSV
// =====================================================

struct HSV {
  float h;
  float s;
  float v;
};

// =====================================================
// CONVERSION SRGB A PWM
// =====================================================

// Convierte un componente RGB sRGB a intensidad lineal.
// Esto permite adaptar los codigos HEX al control PWM
// del LED, en lugar de enviar directamente el valor RGB.

int corregirGamma(int valor) {

  float componente = constrain(valor, 0, 255) / 255.0;

  float intensidadLineal;

  if (componente <= 0.04045) {

    intensidadLineal = componente / 12.92;

  } else {

    intensidadLineal = pow(
      (componente + 0.055) / 1.055,
      2.4
    );
  }

  int pwm = round(intensidadLineal * 255.0);

  return constrain(pwm, 0, 255);
}

// =====================================================
// CONFIGURACION INICIAL
// =====================================================

void setup() {

  Serial.begin(9600);

  pinMode(PIN_ROJO, OUTPUT);
  pinMode(PIN_VERDE, OUTPUT);
  pinMode(PIN_AZUL, OUTPUT);

  pinMode(PIN_BOTON, INPUT_PULLUP);

  lcd.begin(16, 2);
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("GENERADOR");
  lcd.setCursor(0, 1);
  lcd.print("DE PALETAS");

  if (!sensor.begin()) {

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("ERROR SENSOR");
    lcd.setCursor(0, 1);
    lcd.print("TCS34725");

    while (1);
  }

  delay(1500);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Sensor listo");
  lcd.setCursor(0, 1);
  lcd.print("Capturando...");

  delay(1000);

  mostrarModo();
}

// =====================================================
// BUCLE PRINCIPAL
// =====================================================

void loop() {

  controlarBoton();

  // MODO 0: CAPTURAR COLOR
  if (modoActual == 0) {

    if (millis() - ultimaLectura >= INTERVALO_LECTURA) {

      ultimaLectura = millis();

      leerColorSensor();
      mostrarColorBase();
    }
  }

  // MODOS 1-4: MOSTRAR PALETAS
  else {

    if (millis() - ultimoCambioPaleta >= INTERVALO_PALETA) {

      ultimoCambioPaleta = millis();

      mostrarSiguienteColor();
    }
  }
}

// =====================================================
// LECTURA DEL SENSOR
// =====================================================

void leerColorSensor() {

  if (modoActual != 0) {
    return;
  }

  uint16_t r, g, b, c;

  sensor.getRawData(&r, &g, &b, &c);

  Serial.print("R: ");
  Serial.print(r);

  Serial.print(" G: ");
  Serial.print(g);

  Serial.print(" B: ");
  Serial.print(b);

  Serial.print(" C: ");
  Serial.println(c);

  // Restar el fondo
  float corregidoR = (float)r - FONDO_R;
  float corregidoG = (float)g - FONDO_G;
  float corregidoB = (float)b - FONDO_B;

  // Evitar valores negativos
  if (corregidoR < 0) corregidoR = 0;
  if (corregidoG < 0) corregidoG = 0;
  if (corregidoB < 0) corregidoB = 0;

  float intensidad = corregidoR + corregidoG + corregidoB;

  // Comprobar si hay suficiente señal
  if (intensidad < UMBRAL_SENAL) {

    colorBaseR = 0;
    colorBaseG = 0;
    colorBaseB = 0;

    apagarLED();

    return;
  }

  // Normalizar los valores
  float actual[3];

  actual[0] = corregidoR / intensidad;
  actual[1] = corregidoG / intensidad;
  actual[2] = corregidoB / intensidad;

  // Interpolar el color
  interpolarColor(actual, colorBaseR, colorBaseG, colorBaseB);

  // Reproducir el color capturado
  escribirLED(colorBaseR, colorBaseG, colorBaseB);
}

// =====================================================
// INTERPOLACION DE COLORES
// =====================================================

void interpolarColor(float actual[3], int &R, int &G, int &B) {

  float sumaPesos = 0;
  float sumaColores[3] = {0, 0, 0};

  for (int i = 0; i < NUM_COLORES; i++) {

    float sumaReferencia =
      referencias[i][0] +
      referencias[i][1] +
      referencias[i][2];

    if (sumaReferencia <= 0) continue;

    float referenciaNormalizada[3];

    referenciaNormalizada[0] = referencias[i][0] / sumaReferencia;
    referenciaNormalizada[1] = referencias[i][1] / sumaReferencia;
    referenciaNormalizada[2] = referencias[i][2] / sumaReferencia;

    // Distancia euclidea
    float distancia = sqrt(
      pow(actual[0] - referenciaNormalizada[0], 2) +
      pow(actual[1] - referenciaNormalizada[1], 2) +
      pow(actual[2] - referenciaNormalizada[2], 2)
    );

    // Coincidencia exacta
    if (distancia < DISTANCIA_EXACTA) {

      R = coloresLED[i][0];
      G = coloresLED[i][1];
      B = coloresLED[i][2];

      return;
    }

    // Peso inversamente proporcional a la distancia
    float peso = 1.0 / pow(distancia, EXPONENTE_PESO);

    sumaPesos += peso;

    sumaColores[0] += peso * coloresLED[i][0];
    sumaColores[1] += peso * coloresLED[i][1];
    sumaColores[2] += peso * coloresLED[i][2];
  }

  // Calcular color interpolado
  if (sumaPesos > 0) {

    R = constrain(sumaColores[0] / sumaPesos, 0, 255);
    G = constrain(sumaColores[1] / sumaPesos, 0, 255);
    B = constrain(sumaColores[2] / sumaPesos, 0, 255);
  }
}

// =====================================================
// CONTROL DEL LED RGB
// =====================================================

void escribirLED(int R, int G, int B) {

  // Aplicar correccion gamma independiente
  // a cada canal RGB.

  int pwmR = corregirGamma(R);
  int pwmG = corregirGamma(G);
  int pwmB = corregirGamma(B);

  analogWrite(PIN_ROJO, pwmR);
  analogWrite(PIN_VERDE, pwmG);
  analogWrite(PIN_AZUL, pwmB);
}

void apagarLED() {

  analogWrite(PIN_ROJO, 0);
  analogWrite(PIN_VERDE, 0);
  analogWrite(PIN_AZUL, 0);
}

// =====================================================
// MOSTRAR COLOR BASE EN LCD
// =====================================================

void mostrarColorBase() {

  lcd.setCursor(0, 0);
  lcd.print("COLOR CAPTURADO ");

  mostrarHEX(colorBaseR, colorBaseG, colorBaseB);
}

// =====================================================
// MOSTRAR CODIGO HEX EN LCD
// =====================================================

void mostrarHEX(int R, int G, int B) {

  char hex[7];

  sprintf(hex, "%02X%02X%02X", R, G, B);

  lcd.setCursor(0, 1);
  lcd.print("#");
  lcd.print(hex);
  lcd.print("       ");
}

// =====================================================
// CONTROL DEL BOTON
// =====================================================

void controlarBoton() {

  bool lecturaActual = digitalRead(PIN_BOTON);

  if (lecturaActual != lecturaBotonAnterior) {

    ultimoCambioBoton = millis();
  }

  if ((millis() - ultimoCambioBoton) > ANTIRREBOTE) {

    if (lecturaActual != estadoBotonAnterior) {

      estadoBotonAnterior = lecturaActual;

      // Detectar pulsacion
      if (estadoBotonAnterior == LOW) {

        avanzarModo();
      }
    }
  }

  lecturaBotonAnterior = lecturaActual;
}

// =====================================================
// CAMBIAR DE MODO
// =====================================================

void avanzarModo() {

  modoActual++;

  if (modoActual > 4) {
    modoActual = 0;
  }

  indicePaleta = 0;

  lcd.clear();

  if (modoActual == 0) {

    mostrarModo();

    ultimaLectura = 0;

  } else {

    generarPaleta();

    enviarPaletaPorSerie();

    mostrarSiguienteColor();
  }

  ultimoCambioPaleta = millis();
}

// =====================================================
// MOSTRAR NOMBRE DEL MODO
// =====================================================

void mostrarModo() {

  lcd.clear();

  lcd.setCursor(0, 0);

  switch (modoActual) {

    case 0:
      lcd.print("CAPTURAR COLOR");
      lcd.setCursor(0, 1);
      lcd.print("Acerca objeto");
      break;

    case 1:
      lcd.print("MONOCROMATICA");
      break;

    case 2:
      lcd.print("COMPLEMENTARIA");
      break;

    case 3:
      lcd.print("ANALOGA");
      break;

    case 4:
      lcd.print("TRIADICA");
      break;
  }
}

// =====================================================
// GENERACION DE PALETAS
// =====================================================

void generarPaleta() {

  // Convertir el color base a HSV
  HSV base = RGBtoHSV(
    colorBaseR,
    colorBaseG,
    colorBaseB
  );

  float H = base.h;
  float S = base.s;
  float V = base.v;

  HSV color;

  // -------------------------------------------------
  // MONOCROMATICA: 4 COLORES
  // -------------------------------------------------

  if (modoActual == 1) {

    float valores[4] = {
      0.40, 0.60, 0.80, 1.0
    };

    for (int i = 0; i < 4; i++) {

      color.h = H;
      color.s = S;
      color.v = valores[i];

      HSVtoRGB(
        color.h,
        color.s,
        color.v,
        paleta[i][0],
        paleta[i][1],
        paleta[i][2]
      );
    }
  }

  // -------------------------------------------------
  // COMPLEMENTARIA: 4 COLORES
  // -------------------------------------------------

  else if (modoActual == 2) {

    float tonos[4] = {
      H, H, H + 180, H + 180
    };

    float valores[4] = {
      0.90, 0.65, 0.90, 0.65
    };

    for (int i = 0; i < 4; i++) {

      color.h = tonos[i];
      color.s = S;
      color.v = valores[i];

      HSVtoRGB(
        color.h,
        color.s,
        color.v,
        paleta[i][0],
        paleta[i][1],
        paleta[i][2]
      );
    }
  }

  // -------------------------------------------------
  // ANALOGA: 4 COLORES
  // -------------------------------------------------

  else if (modoActual == 3) {

    float tonos[4] = {
      H - 45, H - 15, H + 15, H + 45
    };

    for (int i = 0; i < 4; i++) {

      color.h = tonos[i];
      color.s = S;
      color.v = V;

      HSVtoRGB(
        color.h,
        color.s,
        color.v,
        paleta[i][0],
        paleta[i][1],
        paleta[i][2]
      );
    }
  }

  // -------------------------------------------------
  // TRIADICA: 3 COLORES
  // -------------------------------------------------

  else if (modoActual == 4) {

    float tonos[3] = {
      H,
      H + 120,
      H + 240
    };

    for (int i = 0; i < 3; i++) {

      color.h = tonos[i];
      color.s = S;
      color.v = V;

      HSVtoRGB(
        color.h,
        color.s,
        color.v,
        paleta[i][0],
        paleta[i][1],
        paleta[i][2]
      );
    }
  }

  // El primer color siempre sera exactamente
  // el color base capturado por el sensor.

  paleta[0][0] = colorBaseR;
  paleta[0][1] = colorBaseG;
  paleta[0][2] = colorBaseB;
}

// =====================================================
// ENVIAR PALETA A PALETTE LAB
// =====================================================

void enviarPaletaPorSerie() {

  const char* nombreModo;

  // La triadica tiene 3 colores, las demas 4
  int totalColores = (modoActual == 4) ? 3 : 4;

  switch (modoActual) {

    case 1:
      nombreModo = "MONOCROMATICA";
      break;

    case 2:
      nombreModo = "COMPLEMENTARIA";
      break;

    case 3:
      nombreModo = "ANALOGA";
      break;

    case 4:
      nombreModo = "TRIADICA";
      break;

    default:
      nombreModo = "DESCONOCIDA";
      break;
  }

  Serial.println("INICIO_PALETA");

  Serial.print("TIPO:");
  Serial.println(nombreModo);

  // Enviar los colores correspondientes al modo
  for (int i = 0; i < totalColores; i++) {

    char hex[7];

    sprintf(
      hex,
      "%02X%02X%02X",
      paleta[i][0],
      paleta[i][1],
      paleta[i][2]
    );

    Serial.print("COLOR:#");
    Serial.println(hex);
  }

  Serial.println("FIN_PALETA");
}

// =====================================================
// MOSTRAR SIGUIENTE COLOR DE LA PALETA
// =====================================================

void mostrarSiguienteColor() {

  int totalColores = (modoActual == 4) ? 3 : 4;

  int R = paleta[indicePaleta][0];
  int G = paleta[indicePaleta][1];
  int B = paleta[indicePaleta][2];

  // Reproducir color en el LED
  escribirLED(R, G, B);

  // Mostrar informacion en pantalla
  lcd.clear();

  lcd.setCursor(0, 0);

  switch (modoActual) {

    case 1:
      lcd.print("MONOCROMATICA");
      break;

    case 2:
      lcd.print("COMPLEMENTARIA");
      break;

    case 3:
      lcd.print("ANALOGA");
      break;

    case 4:
      lcd.print("TRIADICA");
      break;
  }

  lcd.setCursor(0, 1);

  lcd.print(indicePaleta + 1);
  lcd.print("/");
  lcd.print(totalColores);
  lcd.print(" ");

  char hex[7];

  sprintf(hex, "%02X%02X%02X", R, G, B);

  lcd.print("#");
  lcd.print(hex);

  // Avanzar al siguiente color
  indicePaleta++;

  if (indicePaleta >= totalColores) {
    indicePaleta = 0;
  }
}

// =====================================================
// CONVERSION RGB A HSV
// =====================================================

HSV RGBtoHSV(int R, int G, int B) {

  float r = R / 255.0;
  float g = G / 255.0;
  float b = B / 255.0;

  float maximo = max(r, max(g, b));
  float minimo = min(r, min(g, b));

  float delta = maximo - minimo;

  HSV resultado;

  // Valor
  resultado.v = maximo;

  // Saturacion
  if (maximo == 0) {
    resultado.s = 0;
  } else {
    resultado.s = delta / maximo;
  }

  // Tono
  if (delta == 0) {

    resultado.h = 0;

  }
  else if (maximo == r) {

    resultado.h = 60.0 * fmod((g - b) / delta, 6.0);

  }
  else if (maximo == g) {

    resultado.h = 60.0 * (((b - r) / delta) + 2.0);

  }
  else {

    resultado.h = 60.0 * (((r - g) / delta) + 4.0);

  }

  if (resultado.h < 0) {
    resultado.h += 360;
  }

  return resultado;
}

// =====================================================
// CONVERSION HSV A RGB
// =====================================================

void HSVtoRGB(
  float H,
  float S,
  float V,
  int &R,
  int &G,
  int &B
) {

  // Normalizar tono
  H = fmod(H, 360.0);

  if (H < 0) {
    H += 360.0;
  }

  float C = V * S;

  float X = C * (
    1 - fabs(fmod(H / 60.0, 2.0) - 1)
  );

  float m = V - C;

  float rojoAux = 0;
  float verdeAux = 0;
  float azulAux = 0;

  if (H >= 0 && H < 60) {

    rojoAux = C;
    verdeAux = X;
    azulAux = 0;

  }
  else if (H >= 60 && H < 120) {

    rojoAux = X;
    verdeAux = C;
    azulAux = 0;

  }
  else if (H >= 120 && H < 180) {

    rojoAux = 0;
    verdeAux = C;
    azulAux = X;

  }
  else if (H >= 180 && H < 240) {

    rojoAux = 0;
    verdeAux = X;
    azulAux = C;

  }
  else if (H >= 240 && H < 300) {

    rojoAux = X;
    verdeAux = 0;
    azulAux = C;

  }
  else {

    rojoAux = C;
    verdeAux = 0;
    azulAux = X;

  }

  // Convertir a RGB de 0 a 255
  R = constrain((rojoAux + m) * 255, 0, 255);
  G = constrain((verdeAux + m) * 255, 0, 255);
  B = constrain((azulAux + m) * 255, 0, 255);
}