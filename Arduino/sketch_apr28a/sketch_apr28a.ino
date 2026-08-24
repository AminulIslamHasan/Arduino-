



#include<Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C Hasan(0x27,16,2);
void setup() {

  Serial.begin(9600);
  for(int i=1;i<=5;i++){
    Hasan.init();
  Hasan.backlight();
  Hasan.setCursor(3,0);
  Hasan.print("Aminul Islam");
  delay(1000);
  Hasan.clear();
  Hasan.setCursor(3,1);
  Hasan.print("How Are YOU");
    delay(1000);
  Hasan.clear();
   Hasan.setCursor(3,0);
  Hasan.print("Fine and YOU1");
    delay(1000);
  Hasan.clear();
  Serial.print(i);

  }


  

}

void loop() {
  // put your main code here, to run repeatedly:

}
