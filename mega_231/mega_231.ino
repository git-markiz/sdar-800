 String Start_greeting = "Starting Mega - 231";   // + KOP

#include <OneWire.h>
#include <GyverStepper.h>
#include <GParser.h>
#include <SoftwareSerial.h>

GStepper<STEPPER4WIRE_HALF> stepper(100, 10, 12, 20, 22);
int posERV;
uint32_t tmrERV;

void(* resetFunc) (void) = 0; // Reset MC function

OneWire ds1(9);
OneWire ds2(7);
OneWire ds3(5);
OneWire ds4(3);
OneWire ds5(32);
OneWire ds6(34);
OneWire ds7(36);
OneWire ds8(38);
OneWire ds9(40);
OneWire ds10(42);
OneWire ds11(44);
OneWire ds12(46);

#define AnalogPIN1 A0  // A4-1 A5-2 A6-3 A7-4  astynan sanaganda
#define AnalogPIN2 A2
#define AnalogPIN3 A4
#define AnalogPIN4 A6

#define AnalogOutputPIN1 2  //??
#define AnalogOutputPIN2 4
#define AnalogOutputPIN3 6
#define AnalogOutputPIN4 8


#define R1 43
#define R2 41 
#define R3 53
#define R4 51
#define R5 50
#define R6 52
#define R7 47
#define R8 48

#define R9 27
#define R10 29
#define R11 31

#define R12 26
#define R13 28
#define R14 30 

//#define pinD26 26
//#define pinD28 28
//#define pinD6 6
//#define pinD7 7
//#define pinD8 8
#define pinD9 21

#define pinD10 33
#define pinD11 35
#define pinD12 37
#define pinD13 39
#define pinD14 23
#define pinD15 25   //  уровень масла

float ft0, ft1, ft2, ft3, ft4, ft5, ft6, ft7, ft8, ft9, ft10, ft11;
String st0, st1, st2, st3, st4, st5, st6, st7, st8, st9, st10, st11;

float AnalogData1, AnalogData2, AnalogData3, AnalogData4, Flow;
int AI1, AI2, AI3, AI4;
int Power;
bool fc1, fc2;
unsigned long previousMillis1 = 0;
unsigned long previousMillis2 = 0;
unsigned long previousMillis = 0;
unsigned long millis_0hz = 0;    // время, когда компрессор был 0
unsigned long millis_accel = 0;   // time accellerate from 0
unsigned long previousMillisPrint = 0;

String inputUART2 = "";
bool stringComplete = false;
bool w = true;
bool e = true;

int CompHzLimit = 100;   // maxRPM;
int com1_speed = 5;
int HZ1, HZ2;
int AnalogUstav1, AnalogUstav2, AnalogUstav3, AnalogUstav4;
int stepERV, dirERV, speedERV;
bool f1, f2;
int currentHz1, currentHz2;
int setHz;
uint8_t RX_Data_size = 7;
byte RX_Data[20];
uint8_t RX_i;
uint8_t co, cRS485;
bool p1, p2;
float IDriver, TAmb, TempModule;

String s_minutes;
String s_seconds;
String str;
String reley;

int Mega_Start = 1;
bool StopData;   //@@@@@@@@@@@@2  Test Only

//SoftwareSerial Serial1 (18, 19);

void setup() {
  Serial.begin(115200);
  Serial.println(Start_greeting);  
  Serial1.begin(9600);
  Serial2.begin(9600);

  Serial3.begin(9600);  //ESP КОММУНИКАЦИЯ

//  inputUART2.reserve(400);
  Serial2.setTimeout(50);
//  Serial3.setTimeout(50);
  initAnalogInputs();
  initDigitalOutputs();
  initDigitalInputs();
  CompOff1();

  stepper.setRunMode(FOLLOW_POS);
  stepper.setMaxSpeed(500);
  stepper.setAcceleration(100);

}


void loop() {


        if (!stepper.tick() && (millis() - tmrERV > 300)) {

          tmrERV = millis();
          stepper.setTarget((posERV * 2) , RELATIVE);
          posERV = 0;
          stepper.disable(); 
       }






  if (millis() - previousMillisPrint >= 10000 ) {  
    previousMillisPrint = millis();
        Print_test();                              //  For tests ONLY @@@@@@@@@@@@@@@@@@@@@@@@@@

      if (millis() > 4000000000) {     // Restart 1 month
          resetFunc();
  
        }

        if (millis() > 12000) {     // Сброс флага старта
          Mega_Start = 0;
        }        

  }

  if (millis() - previousMillis1 >= 400  ) {  // sending Data
    previousMillis1 = millis();
    if (co == 0) {
      SendCompressorsData();
    }
    else if (co == 1) {
      SendTempData();
    } else if (co == 2) {
      SendDigitalInputData();
    } else if (co == 3) {
      CompWork1(HZ1);
    } else if (co == 4) {
      SendAnalogInputData();
    } else if (co == 5) {
      onComp();
    } 

    co++;
    if (co >= 6)
      co = 0;



  }





  if (millis() - previousMillis >= 398) {  // Чтение с драйвера
    previousMillis = millis();
    bool f;
    cRS485++;

    if (cRS485 >= 7) {
      cRS485 = 1;
    }
    if (cRS485 == 1) {
      readHz();
    } else if (cRS485 == 2) {
      readCurrent();
    } else if (cRS485 == 3) {
      readTempAmb();
    } else if (cRS485 == 4) {
      readTempModule();
    } else if (cRS485 == 5) {
      readFlow();
    } else if (cRS485 == 6) {
      readPower();
    }    
  }
  parsingWorkData();
}
void serialEvent1() {
  while (Serial1.available()) {
    int B = Serial1.read();
    float C;
    //Serial.print(" " + String(B));
    if (B == 1) {
      if (cRS485 == 1) {
        Serial1.readBytes(RX_Data, 5);
        if (RX_Data[0] == 3 && RX_Data[1] == 2) {
          C = RX_Data[2] << 8 | RX_Data[3];
          currentHz1 = C / 60;
          //Serial.println("currentHz1=" + String(currentHz1));
        }
      } else if (cRS485 == 2) {
        Serial1.readBytes(RX_Data, 5);
        if (RX_Data[0] == 3 && RX_Data[1] == 2) {
          C = RX_Data[2] << 8 | RX_Data[3];
          IDriver = C / 100;
          //Serial.println("TOK=" + String(IDriver));
        }
      } else if (cRS485 == 3) {
        Serial1.readBytes(RX_Data, 5);
        if (RX_Data[0] == 3 && RX_Data[1] == 2) {
          C = RX_Data[2] << 8 | RX_Data[3];
          TAmb = C / 10;
          //Serial.println("TempAmb=" + String(TAmb));
        }
      } else if (cRS485 == 4) {
        Serial1.readBytes(RX_Data, 5);
        if (RX_Data[0] == 3 && RX_Data[1] == 2) {
          C = RX_Data[2] << 8 | RX_Data[3];
          TempModule = C / 10;
          //Serial.println("TempModule=" + String(TempModule));
        }
      }
    }
  }
}

//--------------------------------

void serialEvent2() {
  while (Serial2.available()) {
    int B = Serial2.read();

    if (B == 2) {  // ReadWater

        Serial2.readBytes(RX_Data, 7);

        unsigned long combinedValue = 0;
        combinedValue |= ((unsigned long)RX_Data[4] << 24);
        combinedValue |= ((unsigned long)RX_Data[5] << 16);
        combinedValue |= ((unsigned long)RX_Data[2] << 8);
        combinedValue |= RX_Data[3];

      Flow = *(float*)&combinedValue;
 
    }

    else if (B == 1) {  // ReadPower

        Serial2.readBytes(RX_Data, 7);


          unsigned long combinedValue = 0;
          combinedValue |= ((unsigned long)RX_Data[2] << 24);
          combinedValue |= ((unsigned long)RX_Data[3] << 16);
          combinedValue |= ((unsigned long)RX_Data[4] << 8);
          combinedValue |= RX_Data[5];

        Power = combinedValue;


    }




  }
}