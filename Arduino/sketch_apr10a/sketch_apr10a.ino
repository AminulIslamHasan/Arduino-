int num=4,num1=8,a=10;
void setup() {
  pinMode(num,OUTPUT);
  pinMode(num1,OUTPUT);
  pinMode(a,OUTPUT);

}

void loop() {
  digitalWrite(num,HIGH);
    delay(2000);
    digitalWrite(num,LOW);
    delay(1000);

  
    digitalWrite(num1,HIGH);
 
   delay(1000);
    digitalWrite(num1,LOW);
       delay(1000);
  digitalWrite(a,HIGH);
    delay(2000);
    digitalWrite(a,LOW);
    delay(1000);


}
