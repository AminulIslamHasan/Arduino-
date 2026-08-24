int red=7,white=6,yellow=8;

void setup() {
  pinMode(red,OUTPUT);
  pinMode(white,OUTPUT);
  pinMode(yellow,OUTPUT);


}

void loop() {
  digitalWrite(red,HIGH);
  delay(2000);
  digitalWrite(red,LOW);
  delay(1000);
    digitalWrite(white,HIGH);
  delay(2000);
  digitalWrite(white,LOW);
  delay(1000);
    digitalWrite(yellow,HIGH);
  delay(2000);
  digitalWrite(yellow,LOW);
  delay(1000);

}
