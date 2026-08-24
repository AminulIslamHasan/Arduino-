
int red = 8;
int green = 10;
int bazzer = 6;
int sensor = 9;

void setup() {

  pinMode(red, OUTPUT);
  pinMode(green, OUTPUT);
  pinMode(bazzer, OUTPUT);
  pinMode(sensor, INPUT);
  Serial.begin(9600);
}

void loop() {

  int Read=digitalRead(sensor);
  if (Read == HIGH) {


    Serial.println("Fire off");
    digitalWrite(bazzer, LOW);
    digitalWrite(green, HIGH);
    digitalWrite(red, LOW);
    delay(1000);

  } else {
    Serial.println("Fire on");
    digitalWrite(bazzer, HIGH);
    digitalWrite(red, HIGH);
    digitalWrite(green, LOW);
    delay(1000);
  }
}
