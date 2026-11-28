#include <ESP32Servo.h>

// ---------------------------- PINES ----------------------------
const int PinDer = 19;
const int PinIzq = 18;
const int PinTrig = 27;
const int PinEcho = 26;
const int PinRuedasNuevas = 32;   // ruedas nuevas (un solo pin para ambas)
const int PinServo = 21;          // servo que desbloquea la pelota de ping pong

// ------------------------- PARAMETROS --------------------------
const float variacionDeDeteccion = 20.0;  // cm: salto de distancia que indica "borde" de un objeto
const float DIST_MAX = 150.0;             // cm: alcance maximo de deteccion pedido
const float DIST_INVALIDA = 999.0;        // valor para "no vi nada"
const float DIST_MIN = 50.0;              // cm: distancia minima a la canasta
const unsigned long tiempoDeGiro = 40;    // ms de cada pulso de giro
const unsigned long tiempoDePaso = 750;   // ms de delay despues de cada paso de giro
const int PWM_GIRO = 255;                 // fuerza del giro (subir si el robot no se mueve)
const int MAX_PASOS_VUELTA = 190;         // pasos para una vuelta completa -> CALIBRAR
const int PASOS_REBUSQUEDA = 15;          // medio ancho del barrido corto al acercarse
const int MIN_PASOS_OBJETO = 2;           // lecturas seguidas para aceptar un objeto (filtra ruido)
const unsigned long DELAY_PRINT = 60;     // ms de espera despues de cada print (evita ruido de motores en el serial)
const float velocidad = 30;               // cm/s con los motores al 100% (CALIBRAR)
const unsigned long PERIODO_AVANCE = 100; // ms: periodo del PWM lento al avanzar
const float CICLO_AVANCE = 0.75;           // fraccion del periodo con motores encendidos (0.0 - 1.0)

// ----------------------- LANZAMIENTO ---------------------------
const int anguloBloqueado = 180;                 // angulo con la pelota cargada -> CALIBRAR
const int anguloDesbloqueado = 40;               // angulo para soltar la pelota -> CALIBRAR
const unsigned long tiempoServo = 1000;          // ms para que el servo llegue a su posicion
const unsigned long tiempoAsentamiento = 1000;   // ms: tiempo que giran las ruedas para acelerar
const unsigned short anchoDePulso = 40;          // porcentaje de tiempo que pasan las ruedas acelerando
const int ciclosPWM = 250;                       // Ciclos del PWM antes de lanzar la pelota

Servo servoPelota;


// ------------------------- SERIAL ------------------------------
// Espera a que el print termine de salir por el UART y deja un margen antes de
// que arranque cualquier motor (los arranques hunden la alimentacion y ensucian el serial)
void esperarSerial(){
  Serial.flush();
  delay(DELAY_PRINT);
}


// ------------------------- SENSOR ------------------------------
float leerDistancia(){
  digitalWrite(PinTrig, LOW);
  delayMicroseconds(2);
  digitalWrite(PinTrig, HIGH);
  delayMicroseconds(10);
  digitalWrite(PinTrig, LOW);

  // 9000 us ~ 150 cm de ida y vuelta: no tiene sentido esperar mas
  unsigned long t = pulseIn(PinEcho, HIGH, 9000UL);
  if (t == 0) return DIST_INVALIDA;

  float distancia = t * 0.0343 / 2;
  if (distancia > DIST_MAX) return DIST_INVALIDA;
  return distancia;
}


float mediana(float a, float b, float c){
  if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
  if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
  return c;
}


// Mediana de 3 lecturas: ignora lecturas sueltas erroneas
float medirDistancia(){
  float a = leerDistancia(); delay(30);   // pausa para que no se mezclen los ecos
  float b = leerDistancia(); delay(30);
  float c = leerDistancia();
  float d = mediana(a, b, c);

  if (d >= DIST_INVALIDA) Serial.println("Distancia: ---");
  else { Serial.print("Distancia: "); Serial.print(d, 1); Serial.println(" cm"); }
  esperarSerial();
  return d;
}


// ------------------------- MOVIMIENTO --------------------------
// Con PWM lento la velocidad media es (velocidad * ciclo)
unsigned long tiempoDeAvance(float d){
  return (d/velocidad)*1000;
}


void girarHorario(int ms){
  analogWrite(PinIzq, PWM_GIRO);
  delay(ms);
  analogWrite(PinIzq, 0);
}


void girarAntiHorario(int ms){
  analogWrite(PinDer, PWM_GIRO);
  delay(ms);
  analogWrite(PinDer, 0);
}


// PWM lento "a mano": pulsos con los motores a fondo (torque completo) y pausas
// entre ellos. La velocidad media baja, pero cada pulso vence la friccion.
void avanzar(float dist){
  unsigned long msTotal = tiempoDeAvance(dist);
  unsigned long msOn = PERIODO_AVANCE * CICLO_AVANCE;
  unsigned long msOff = PERIODO_AVANCE - msOn;
  unsigned long ciclos = msTotal / PERIODO_AVANCE;

  for (unsigned long i = 0; i < ciclos; i++){
    analogWrite(PinDer, 255);
    analogWrite(PinIzq, 255);
    delay(msOn);
    analogWrite(PinDer, 0);
    analogWrite(PinIzq, 0);
    delay(msOff);
  }

  analogWrite(PinDer, 0);
  analogWrite(PinIzq, 0);
}


// Un paso de giro + espera a que el robot se asiente (si no, el sonar mide con vibracion)
void girarPaso(bool sentido){
  if (sentido) girarAntiHorario(tiempoDeGiro);
  else         girarHorario(tiempoDeGiro);
  delay(tiempoDePaso);
}


void girar(bool sentido, int pasos){
  for (int i = 0; i < pasos; i++) girarPaso(sentido);
}


// ------------------------- LANZAMIENTO -------------------------
// Primero el servo desbloquea la pelota de ping pong (flywheel)
void desbloquearPelota(){
  servoPelota.write(anguloDesbloqueado);
  delay(tiempoServo);
}

void encenderRuedas(){
  analogWrite(PinRuedasNuevas, 250);
  delay(tiempoAsentamiento);
}

void PWMLanzamiento(int c){
  for(int i = 0; i < c; i++){
    analogWrite(PinRuedasNuevas, 250);
    delay(anchoDePulso/2);
    analogWrite(PinRuedasNuevas, 0);
    delay((255-anchoDePulso)/2);
  }
}

void lanzamiento(){
  encenderRuedas();
  PWMLanzamiento(ciclosPWM);
  desbloquearPelota();
  PWMLanzamiento(100);
}

// ------------------------- BUSQUEDA ----------------------------
// Gira paso a paso buscando un objeto MAS CERCANO que lo que hay a sus lados
// (la canasta). Detecta el borde de entrada (la distancia cae de golpe) y el de
// salida. Al terminar, deja al robot mirando al centro del objeto.
// Devuelve la distancia al objeto, o -1 si no lo encontro.
float buscar(bool sentido, int maxPasos){
  float previa = medirDistancia();
  float minima = DIST_INVALIDA;
  int pasosDentro = 0;
  bool dentro = false;

  for (int paso = 0; paso < maxPasos; paso++){
    girarPaso(sentido);
    float d = medirDistancia();

    if (!dentro){
      // Borde de entrada: lectura valida y mucho mas cerca que la anterior
      if (d < DIST_INVALIDA && (previa - d) > variacionDeDeteccion){
        dentro = true;
        minima = d;
        pasosDentro = 1;
      }
    } else {
      bool sigueEnObjeto = (d < DIST_INVALIDA && (d - minima) <= variacionDeDeteccion);

      if (sigueEnObjeto){
        pasosDentro++;
        if (d < minima) minima = d;
      } else {
        // Borde de salida
        if (pasosDentro >= MIN_PASOS_OBJETO){
          // Estamos un paso pasados del final: volver hasta la mitad del objeto
          girar(!sentido, (pasosDentro) / 2);
          Serial.print("Objeto encontrado, ancho en pasos: ");
          Serial.println(pasosDentro);
          esperarSerial();
          delay(500);
          return minima;
        }
        dentro = false;   // fue ruido, seguir buscando
      }
    }
    previa = d;
  }

  // Termino el barrido sin ver el borde de salida (estaba sobre el objeto)
  if (dentro && pasosDentro >= MIN_PASOS_OBJETO){
    girar(!sentido, (pasosDentro - 1) / 2);
    delay(500);
    return minima;
  }

  // No encontro la canasta
  delay(500);
  return -1;
}


void busqueda(){
  bool sentido = true;
  float d = -1;
  int intentos = 0;

  // 1) Busqueda inicial: vuelta completa; si no hay nada, avanzar un poco y reintentar
  while (d < 0 && intentos < 5){
    d = buscar(sentido, MAX_PASOS_VUELTA);
    if (d < 0){
      Serial.println("No encontrado, avanzo y reintento");
      esperarSerial();
      avanzar(15);
      intentos++;
    }
  }
  if (d < 0){
    Serial.println("Objetivo no encontrado");
    esperarSerial();
    return;
  }

  Serial.print("Se encontro a la distancia: ");
  Serial.println(d);
  esperarSerial();
  delay(1500);

  // 2) Acercarse: avanzar un poco, y corregir el rumbo con un barrido corto
  while (d > DIST_MIN){
    avanzar(min(d / 4, abs(d - DIST_MIN))/3);

    girar(!sentido, PASOS_REBUSQUEDA);                  // volver atras del objeto
    float nd = buscar(sentido, 2 * PASOS_REBUSQUEDA);   // y barrer cruzandolo
    if (nd < 0) nd = buscar(sentido, MAX_PASOS_VUELTA); // lo perdi: busqueda amplia
    if (nd < 0){
      Serial.println("Perdi el objetivo");
      esperarSerial();
      return;
    }

    d = nd;
    Serial.println(d);
    esperarSerial();
    delay(100);
  }

  Serial.println("Listo para lanzar");
  esperarSerial();
}


void setup() {
  Serial.begin(115200);
  pinMode(PinDer, OUTPUT);
  pinMode(PinIzq, OUTPUT);
  pinMode(PinTrig, OUTPUT);
  pinMode(PinEcho, INPUT);
  pinMode(PinRuedasNuevas, OUTPUT);

  servoPelota.attach(PinServo);
  servoPelota.write(anguloBloqueado);

  digitalWrite(PinDer, LOW);
  digitalWrite(PinIzq, LOW);
  digitalWrite(PinTrig, LOW);
  analogWrite(PinRuedasNuevas, 0);

  delay(5000);

  //----------------------------------------------------------//


  //Busqueda
  busqueda();
  //Lanzamiento
  lanzamiento();
 
  delay(500);
  servoPelota.write(anguloBloqueado);
}


void loop() {

}


