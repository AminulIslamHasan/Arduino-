int r=5,g=6,b=3;

void setup() {
  pinMode(r,OUTPUT);
    pinMode(g,OUTPUT);
      pinMode(b,OUTPUT);

}

void loop() {
  digitalWrite(r,HIGH);
  delay(1000);
   digitalWrite(r,LOW);
  delay(2000);
    digitalWrite(g,HIGH);
  delay(1000);
   digitalWrite(g,LOW);
  delay(2000);
    digitalWrite(b,HIGH);
  delay(1000);
   digitalWrite(b,LOW);
  delay(2000);
}
