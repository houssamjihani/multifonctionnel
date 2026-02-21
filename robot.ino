#include <WiFi.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <MFRC522.h>
#include <IRremote.hpp>
#include <RCSwitch.h>

// ================= TFT =================
#define TFT_CS   4
#define TFT_DC   17
#define TFT_RST  18
Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);

// ================= RFID =================
#define RFID_SS   33
#define RFID_RST  22
MFRC522 rfid(RFID_SS, RFID_RST);

// ================= IR =================
#define IR_RX_PIN 19
#define IR_TX_PIN 27
uint32_t lastIrCode = 0;
decode_type_t lastIrProtocol = UNKNOWN;
bool irCodeReceived = false;

// ================= 433MHz =================
#define RF433_RX_PIN 34
#define RF433_TX_PIN 23
RCSwitch rf433 = RCSwitch();
uint32_t lastRF433Code = 0;
bool rf433CodeReceived = false;

// ================= Buttons =================
#define BTN_UP     12
#define BTN_DOWN   32
#define BTN_OK     5
#define BTN_BACK   13
#define BTN_MENU   14

// ================= Main Menu =================
String mainMenu[] = {"SCAN WIFI","RFID SCAN","IR SCAN","433MHz SCAN","SETTING"};
const int mainMenuSize = 5;
int mainIndex = 0;
String icons[] = {"[W]", "[R]", "[I]", "[4]", "[S]"};

// ================= Theme =================
uint16_t bgColor = ST77XX_BLACK;
uint16_t textColor = ST77XX_WHITE;
enum Theme { DARK, LIGHT, BLUE };
Theme currentTheme = DARK;

// ================= States =================
enum State { MENU_MAIN, MENU_WIFI, WIFI_INFO, RFID_WAIT, IR_WAIT, RF433_WAIT, MENU_SETTINGS };
State currentState = MENU_MAIN;
State previousState = MENU_MAIN;

// ================= Settings =================
String settingsMenu[] = {"Color Theme", "Reset"};
int settingsSize = 2;
int settingsIndex = 0;

// ================= Draw Main Menu =================
void drawMainMenu() {
  tft.fillScreen(bgColor);
  tft.setTextSize(2);
  int startY = 110, spacing = 35;
  for (int i = 0; i < mainMenuSize; i++) {
    int y = startY + i * spacing;
    if (i == mainIndex) { tft.fillRect(10, y-5, 230, 30, textColor); tft.setTextColor(bgColor);}
    else tft.setTextColor(textColor);
    tft.setCursor(20, y);
    tft.print(icons[i] + " " + mainMenu[i]);
  }
}

// ================= WiFi =================
String wifiList[20]; int wifiCount=0, wifiIndex=0;
void drawWifiList() {
  tft.fillScreen(bgColor); tft.setTextColor(textColor); tft.setTextSize(2);
  tft.setCursor(10,60); tft.println("WiFi Networks");
  int startY=100,spacing=30;
  for(int i=0;i<wifiCount+1;i++){
    int y=startY+i*spacing;
    if(i==wifiIndex){tft.fillRect(5,y-5,230,28,textColor); tft.setTextColor(bgColor);}
    else tft.setTextColor(textColor);
    tft.setCursor(10,y);
    if(i==wifiCount) tft.print("RESCAN"); else tft.print(wifiList[i]);
  }
}
void drawWifiInfo(int i){
  tft.fillScreen(bgColor); tft.setTextColor(textColor); tft.setTextSize(2);
  tft.setCursor(10,80); tft.print("SSID: "); tft.println(WiFi.SSID(i));
  tft.setCursor(10,130); tft.print("MAC: "); tft.println(WiFi.BSSIDstr(i));
  tft.setCursor(10,180); tft.print("RSSI: "); tft.print(WiFi.RSSI(i)); tft.println(" dBm");
  tft.setCursor(10,250); tft.println("BACK to return");
}
void scanWiFi(){
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setTextColor(textColor); tft.setCursor(40,150); tft.print("Scanning...");
  WiFi.mode(WIFI_STA); WiFi.disconnect(true); delay(500);
  wifiCount=WiFi.scanNetworks(); if(wifiCount>20) wifiCount=20;
  for(int i=0;i<wifiCount;i++) wifiList[i]=WiFi.SSID(i);
  wifiIndex=0; previousState=currentState; currentState=MENU_WIFI; drawWifiList();
}

// ================= RFID =================
void drawRFIDWait(){
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setTextColor(textColor);
  tft.setCursor(40,120); tft.println("RFID SCAN");
  tft.setCursor(40,170); tft.println("Waiting for card...");
  tft.setCursor(40,220); tft.println("BACK to return");
}
void checkRFID(){
  if(!rfid.PICC_IsNewCardPresent()) return; if(!rfid.PICC_ReadCardSerial()) return;
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setTextColor(textColor); tft.setCursor(30,100); tft.println("CARD UID");
  tft.setCursor(30,150);
  for(byte i=0;i<rfid.uid.size;i++){if(rfid.uid.uidByte[i]<0x10) tft.print("0"); tft.print(rfid.uid.uidByte[i],HEX); tft.print(" ");}
  rfid.PICC_HaltA(); rfid.PCD_StopCrypto1();
}

// ================= IR =================
void drawIRWait(){
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setTextColor(textColor);
  tft.setCursor(40,100); tft.println("IR SCAN"); 
  tft.setCursor(20,150); tft.println("Waiting IR signal...");
  tft.setCursor(20,200); tft.println("Press OK to SEND");
  tft.setCursor(20,250); tft.println("BACK to return");
}
void checkIR(){
  if(IrReceiver.decode()){lastIrCode=IrReceiver.decodedIRData.decodedRawData; lastIrProtocol=IrReceiver.decodedIRData.protocol; irCodeReceived=true;
    tft.fillScreen(bgColor); tft.setTextSize(2); tft.setCursor(10,100); tft.println("HEX: 0x"+String(lastIrCode,HEX));
    tft.setCursor(10,150); tft.print("Protocol: "); tft.println(lastIrProtocol);
    tft.setCursor(10,200); tft.println("Press OK to SEND");
    IrReceiver.resume();}
}

// ================= 433MHz =================
void draw433Wait(){
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setCursor(30,120); tft.setTextColor(textColor); tft.println("433MHz SCAN");
  tft.setCursor(30,160); tft.println("Waiting 433 signal...");
  tft.setCursor(30,200); tft.println("Press OK to SEND");
  tft.setCursor(30,240); tft.println("BACK to return");
}
void checkRF433(){
  if(rf433.available()){lastRF433Code=rf433.getReceivedValue(); if(lastRF433Code!=0){rf433CodeReceived=true;
  tft.fillScreen(bgColor); tft.setTextSize(2); tft.setCursor(10,120); tft.println("433MHz CODE: "+String(lastRF433Code));
  tft.setCursor(10,160); tft.println("Press OK to SEND");} rf433.resetAvailable();}
}

// ================= SETTINGS =================
void drawSettingsMenu(int index){
  tft.fillScreen(bgColor); tft.setTextSize(2);
  for(int i=0;i<settingsSize;i++){
    int y = 130 + i*35;
    if(i==index){ tft.fillRect(10,y-5,220,30,textColor); tft.setTextColor(bgColor);}
    else tft.setTextColor(textColor);
    tft.setCursor(20,y); tft.print(settingsMenu[i]);
  }
}
void changeSettings(){
  if(settingsIndex==0){ // Color Theme
    if(currentTheme==DARK){currentTheme=LIGHT; bgColor=ST77XX_WHITE; textColor=ST77XX_BLACK;}
    else if(currentTheme==LIGHT){currentTheme=BLUE; bgColor=ST77XX_BLUE; textColor=ST77XX_WHITE;}
    else{currentTheme=DARK; bgColor=ST77XX_BLACK; textColor=ST77XX_WHITE;}
  }
  else if(settingsIndex==1){ // Reset
    currentTheme=DARK; bgColor=ST77XX_BLACK; textColor=ST77XX_WHITE;
    mainIndex = 0; previousState = MENU_MAIN; currentState = MENU_MAIN;
    drawMainMenu(); return;
  }
  drawSettingsMenu(settingsIndex);
}

// ================= Buttons =================
void handleButtons(){
  // UP/DOWN for Menu
  if(digitalRead(BTN_UP)==LOW){
    if(currentState==MENU_MAIN) mainIndex=(mainIndex-1+mainMenuSize)%mainMenuSize;
    else if(currentState==MENU_WIFI) wifiIndex=(wifiIndex-1+wifiCount+1)%(wifiCount+1);
    else if(currentState==MENU_SETTINGS) settingsIndex=(settingsIndex-1+settingsSize)%settingsSize;
    if(currentState==MENU_MAIN) drawMainMenu();
    else if(currentState==MENU_WIFI) drawWifiList();
    else if(currentState==MENU_SETTINGS) drawSettingsMenu(settingsIndex);
    delay(200);
  }
  if(digitalRead(BTN_DOWN)==LOW){
    if(currentState==MENU_MAIN) mainIndex=(mainIndex+1)%mainMenuSize;
    else if(currentState==MENU_WIFI) wifiIndex=(wifiIndex+1)%(wifiCount+1);
    else if(currentState==MENU_SETTINGS) settingsIndex=(settingsIndex+1)%settingsSize;
    if(currentState==MENU_MAIN) drawMainMenu();
    else if(currentState==MENU_WIFI) drawWifiList();
    else if(currentState==MENU_SETTINGS) drawSettingsMenu(settingsIndex);
    delay(200);
  }

  // OK button
  if(digitalRead(BTN_OK)==LOW){
    if(currentState==MENU_MAIN && mainIndex==0) scanWiFi();
    else if(currentState==MENU_MAIN && mainIndex==1){previousState=currentState; currentState=RFID_WAIT; drawRFIDWait();}
    else if(currentState==MENU_MAIN && mainIndex==2){previousState=currentState; currentState=IR_WAIT; drawIRWait();}
    else if(currentState==MENU_MAIN && mainIndex==3){previousState=currentState; currentState=RF433_WAIT; draw433Wait();}
    else if(currentState==MENU_MAIN && mainIndex==4){previousState=currentState; currentState=MENU_SETTINGS; drawSettingsMenu(settingsIndex);}
    else if(currentState==MENU_WIFI){if(wifiIndex==wifiCount) scanWiFi(); else{previousState=currentState; currentState=WIFI_INFO; drawWifiInfo(wifiIndex);}}
    else if(currentState==IR_WAIT && irCodeReceived){IrSender.sendNEC(lastIrCode,32); tft.setCursor(10,210); tft.println("IR SENT !");}
    else if(currentState==RF433_WAIT && rf433CodeReceived){rf433.send(lastRF433Code,32); tft.setCursor(10,210); tft.println("433MHz SENT !"); rf433CodeReceived=false;}
    else if(currentState==MENU_SETTINGS){changeSettings();}
    delay(300);
  }

  // BACK button
  if(digitalRead(BTN_BACK)==LOW){currentState=previousState; if(currentState==MENU_MAIN) drawMainMenu();
    else if(currentState==MENU_WIFI) drawWifiList();
    else if(currentState==MENU_SETTINGS) drawSettingsMenu(settingsIndex);
    delay(300);
  }

  // MENU button
  if(digitalRead(BTN_MENU)==LOW){currentState=MENU_MAIN; drawMainMenu(); delay(300);}
}

// ================= Setup =================
void setup(){
  pinMode(BTN_UP,INPUT_PULLUP); pinMode(BTN_DOWN,INPUT_PULLUP);
  pinMode(BTN_OK,INPUT_PULLUP); pinMode(BTN_BACK,INPUT_PULLUP); pinMode(BTN_MENU,INPUT_PULLUP);

  SPI.begin(25,21,26);
  tft.init(240,320); tft.setRotation(0);

  rfid.PCD_Init();
  IrReceiver.begin(IR_RX_PIN,DISABLE_LED_FEEDBACK);
  IrSender.begin(IR_TX_PIN);

  rf433.enableReceive(RF433_RX_PIN);
  rf433.enableTransmit(RF433_TX_PIN);

  drawMainMenu();
}

// ================= Loop =================
void loop(){
  handleButtons();
  if(currentState==RFID_WAIT) checkRFID();
  if(currentState==IR_WAIT) checkIR();
  if(currentState==RF433_WAIT) checkRF433();
}