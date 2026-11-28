const int PinDer = 19;
const int PinIzq = 18;
const int PinTrig = 27;
const int PinEcho = 26;
const float variacionDeDeteccion = 20.0;
const unsigned long tiempoDeGiro = 30;
const float velocidad = 30; // cm/s

float promedio(float v[], unsigned int n){
  float suma = 0;
  for(int i = 0; i < n; i++){
    suma += v[i];
  }
  return suma/n;
}

float maximo(float v[], unsigned int n){
  float max = v[0];
  for(int i = 1; i < n; i++)
    if(max < v[i]) max = v[i];
 
  return max;
}

unsigned long tiempoDeAvance(float d){
  return (d/velocidad) * 1000;
}

float leerDistancia(){
  digitalWrite(PinTrig, HIGH);
  delayMicroseconds(10);
  digitalWrite(PinTrig, LOW);
  unsigned long t = pulseIn(PinEcho, HIGH, 30000UL);

  if (t == 0) {
    Serial.println("Fuera de rango");
    return 400.0;
  } else {
    float distancia = t * 0.0343 / 2;
    Serial.print("Distancia: ");
    Serial.print(distancia, 1);
    Serial.println(" cm");
    return distancia;
  }
}

float medirDistancia(){
  unsigned int medidas = 3;
  float dist[medidas];
  for(int i = 0; i < medidas; i++)
    dist[i] = leerDistancia();
  return promedio(dist, medidas);
}

void girarHorario(int ms){
  analogWrite(PinIzq, 150);
  delay(ms);
  analogWrite(PinIzq, 0);
}

void girarAntiHorario(int ms){
  analogWrite(PinDer, 150);
  delay(ms);
  analogWrite(PinDer, 0);
}

void avanzar(float dist){
  unsigned long ms = tiempoDeAvance(dist);

  analogWrite(PinDer, 255);
  analogWrite(PinIzq, 255);
  delay(ms);
  analogWrite(PinDer, 0);
  analogWrite(PinIzq, 0);
}

float encontrar(bool sentido){
  bool encontrado = false;
  unsigned short cont = 0;
  while(!encontrado || cont < 1000){
    unsigned int m = 5;
    float distancias[m];

    for(int i = 0; i < m; i++){
      distancias[i] = medirDistancia();
      delay(100);
      if(sentido) girarAntiHorario(tiempoDeGiro);
      else girarHorario(tiempoDeGiro);
      delay(150);
    }

    float prom = promedio(distancias, m);
    float max = maximo(distancias, m);

    encontrado = (abs(max - prom) > variacionDeDeteccion);
    cont ++;
  }

  return medirDistancia();
}

void main(){
  bool sentido = true;
  float d = encontrar(sentido);
  Serial.println("Se encontro a la distancia: " + d);
  delay(100);

  while(d > 30.0){
    avanzar(d/2);
    if(sentido) girarAntiHorario(500);
    else girarHorario(500);

    sentido = !sentido;
    d = encontrar(sentido);
    Serial.println(d);
    delay(100);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PinDer, OUTPUT);
  pinMode(PinIzq, OUTPUT);
  pinMode(PinTrig, OUTPUT);
  pinMode(PinEcho, INPUT);

  digitalWrite(PinDer, LOW);
  digitalWrite(PinIzq, LOW);
  digitalWrite(PinTrig, LOW);

  delay(5000);

  //----------------------------------------------------------//
 
  main();
}

void loop() {
 
}

