#include <Arduino.h>
// Mega, original motor mapping. One 700 ms move per serial command.
const byte pins[4][2]={{4,5},{3,2},{11,10},{9,8}};
bool running=false;
unsigned long started;
void stopAll(){
  for(byte i=0;i<4;i++){
    analogWrite(pins[i][0],0);
    analogWrite(pins[i][1],0);
  }
  running=false;
}
void setup(){
  Serial.begin(115200);
  for(byte i=0;i<4;i++) for(byte j=0;j<2;j++) pinMode(pins[i][j],OUTPUT);
  stopAll();
  Serial.println(F("1 left 120, 2 right 120, 3 left 180, 4 right 180, s stop"));
}
void loop(){
  if(running && millis()-started>=700){stopAll(); Serial.println(F("STOP"));}
  if(!Serial.available()) return;
  char c=Serial.read();
  if(c=='s'||c=='S'){stopAll();while(Serial.available())Serial.read();return;}
  if(running||c<'1'||c>'4') return;
  bool left=c=='1'||c=='3';
  int speed=c<'3'?120:180;
  Serial.print(left?F("LEFT "):F("RIGHT "));Serial.println(speed);
  for(byte i=0;i<4;i++){
    bool positive=(i==0||i==2)==left;
    analogWrite(pins[i][positive?0:1],speed);
  }
  started=millis();
  running=true;
}
