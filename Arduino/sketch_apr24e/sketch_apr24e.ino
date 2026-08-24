void setup() {

pinMode(9,OUTPUT);

}

void loop() {

  int i=1;
 for(i=1;i<=5;i=i+1){
  digitalWrite(9,HIGH);
  delay(1000);
  digitalWrite(9,LOW);
  delay(1000);
 } 
 delay(5000);
}
