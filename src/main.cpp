#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <XPT2046_Touchscreen.h>

// Acquirer FunOS - ESP32-S3 N16R8
// Shared SPI: SCK=12, MOSI=11, MISO=13
static constexpr int PIN_TFT_CS=14, PIN_TFT_DC=8, PIN_TFT_RST=6, PIN_BACKLIGHT=15;
static constexpr int PIN_TOUCH_CS=10, PIN_TOUCH_IRQ=5, PIN_SD_CS=9;
static constexpr int PIN_LEFT=1, PIN_RIGHT=2, PIN_SELECT=21, PIN_BACK=47;
static constexpr int PIN_BUZZER=7;
static constexpr int SW=320, SH=240;

Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
XPT2046_Touchscreen touch(PIN_TOUCH_CS, PIN_TOUCH_IRQ);

enum Screen { MENU, SNAKE, BREAKOUT, FLAPPY, BUBBLE, HELP };
Screen screenNow=MENU;
int menuIndex=0, score=0, bestScores[4]={0,0,0,0};
bool sdReady=false, soundOn=true, gameOver=false, paused=false;
uint32_t lastFrame=0, lastInput=0, lastTouch=0;
bool oldLeft=false,oldRight=false,oldSelect=false,oldBack=false;
int touchX=-1,touchY=-1;
const char* gameNames[]={"SNAKE","BREAKOUT","FLAPPY","BUBBLE POP","HOW TO PLAY"};
const uint16_t C_BG=0x0861,C_PANEL=0x18E3,C_CYAN=0x07FF,C_YELLOW=0xFFE0,C_GREEN=0x07E0,C_RED=0xF800,C_WHITE=0xFFFF,C_GREY=0x8410,C_PINK=0xF81F;

void beep(int f=1100,int ms=35){ if(soundOn) tone(PIN_BUZZER,f,ms); }
bool pressed(int pin){return digitalRead(pin)==LOW;}
struct Input {bool left,right,select,back; bool tap; int x,y;};
Input readInput(){
  Input in{}; in.left=pressed(PIN_LEFT); in.right=pressed(PIN_RIGHT);
  in.select=pressed(PIN_SELECT); in.back=pressed(PIN_BACK);
  in.tap=false;
  if(touch.touched() && millis()-lastTouch>130){
    TS_Point p=touch.getPoint();
    // 9-point calibration collected earlier in portrait orientation, transformed for rotation 1.
    int px=constrain(map(p.y,214,3793,0,319),0,319);
    int py=constrain(map(p.x,299,3782,0,239),0,239);
    in.x=319-px; in.y=py; in.tap=true; lastTouch=millis();
  }
  if(in.left&&!oldLeft) beep(760,22);
  if(in.right&&!oldRight) beep(880,22);
  if(in.select&&!oldSelect) beep(1250,45);
  if(in.back&&!oldBack) beep(520,60);
  oldLeft=in.left;oldRight=in.right;oldSelect=in.select;oldBack=in.back;
  return in;
}
void centerText(const char*s,int y,uint8_t size,uint16_t color){
  tft.setTextSize(size);tft.setTextColor(color);int16_t x1,y1;uint16_t w,h;
  tft.getTextBounds(s,0,y,&x1,&y1,&w,&h);tft.setCursor((SW-(int)w)/2,y);tft.print(s);
}
void header(const char*name){
  tft.fillScreen(C_BG);tft.fillRect(0,0,SW,30,C_PANEL);
  tft.setTextColor(C_CYAN);tft.setTextSize(2);tft.setCursor(9,7);tft.print(name);
  tft.setTextSize(1);tft.setTextColor(C_WHITE);tft.setCursor(253,11);tft.print("ACQ FUN");
}
void drawMenu(){
  header("GAME HUB");
  tft.setTextColor(C_GREY);tft.setTextSize(1);tft.setCursor(12,38);tft.print("ESP32-S3 N16R8  |  TOUCH + 4 BUTTONS");
  for(int i=0;i<5;i++){
    int y=57+i*33;bool active=i==menuIndex;
    tft.fillRoundRect(24,y,272,27,6,active?C_CYAN:C_PANEL);
    tft.setTextColor(active?C_BG:C_WHITE);tft.setTextSize(2);tft.setCursor(37,y+6);tft.print(active?"> ":"  ");tft.print(gameNames[i]);
    if(i<4){tft.setTextSize(1);tft.setCursor(254,y+9);tft.print(bestScores[i]);}
  }
  tft.setTextSize(1);tft.setTextColor(C_GREY);tft.setCursor(12,230);tft.print("LEFT/RIGHT: SELECT   SELECT: PLAY   BACK: MENU");
}
void drawHelp(){
  header("HOW TO PLAY");
  const char* lines[]={"LEFT / RIGHT : move or steer","SELECT : action / jump / start","BACK : pause or return to menu","Touch : tap controls on screen","Buzzer : sound feedback","", "Snake: eat dots, avoid walls/body","Breakout: move paddle, clear blocks","Flappy: SELECT or tap to flap","Bubble: tap bubbles or use SELECT"};
  tft.setTextSize(1);tft.setTextColor(C_WHITE);
  for(int i=0;i<10;i++){tft.setCursor(18,48+i*17);tft.print(lines[i]);}
  tft.setTextColor(C_CYAN);tft.setCursor(18,222);tft.print("BACK to return"); 
}
void enterGame(Screen s){screenNow=s;score=0;gameOver=false;paused=false;lastFrame=millis();beep(1500,90);}

struct Point{int x,y;};
Point snake[120];int snakeLen=4,dirX=1,dirY=0,foodX=10,foodY=7;uint32_t snakeTick=0;
void resetSnake(){snakeLen=4;for(int i=0;i<snakeLen;i++)snake[i]={8-i,7};dirX=1;dirY=0;foodX=random(2,28);foodY=random(2,18);score=0;gameOver=false;}
void drawSnake(){
  header("SNAKE");tft.setTextColor(C_YELLOW);tft.setTextSize(1);tft.setCursor(250,11);tft.printf("S:%d",score);
  for(int i=0;i<snakeLen;i++)tft.fillRoundRect(12+snake[i].x*10,40+snake[i].y*9,9,8,2,i?C_GREEN:C_CYAN);
  tft.fillCircle(12+foodX*10+4,40+foodY*9+4,4,C_RED);
  tft.drawRect(10,38,300,182,C_GREY);
  if(paused)centerText("PAUSED",112,3,C_YELLOW);
  if(gameOver){tft.fillRect(50,88,220,70,C_PANEL);centerText("GAME OVER",99,2,C_RED);centerText("SELECT: RETRY  BACK: MENU",130,1,C_WHITE);}
}
void updateSnake(Input in){
  if(in.back){if(gameOver){screenNow=MENU;return;}paused=!paused;beep();return;}
  if(gameOver){if(in.select||in.tap)resetSnake();return;}
  if(in.left&&dirY==0){dirX=0;dirY=-1;} if(in.right&&dirY==0){dirX=0;dirY=1;}
  if(in.tap){if(in.x<SW/2){dirX=0;dirY=-1;}else{dirX=0;dirY=1;}}
  if(in.select&&dirX==0){dirX=1;dirY=0;}
  if(paused)return;
  if (millis() - snakeTick < 145) return;
  snakeTick = millis();
  Point h={snake[0].x+dirX,snake[0].y+dirY};
  if(h.x<0||h.x>=29||h.y<0||h.y>=19){gameOver=true;beep(180,300);return;}
  for(int i=0;i<snakeLen;i++)if(h.x==snake[i].x&&h.y==snake[i].y){gameOver=true;beep(180,300);return;}
  bool eat=h.x==foodX&&h.y==foodY;
  if(eat&&snakeLen<119){snakeLen++;score+=10;foodX=random(1,28);foodY=random(1,18);beep(1600,55);}
  for (int i = snakeLen - 1; i > 0; i--) {
    snake[i] = snake[i - 1];
  }
  snake[0] = h;
  bestScores[0]=max(bestScores[0],score);
}

int paddleX=135,ballX=160,ballY=170,ballDX=2,ballDY=-3,bricks[4][10],lives=3;
void resetBreakout(){paddleX=135;ballX=160;ballY=170;ballDX=2;ballDY=-3;score=0;lives=3;gameOver=false;for(auto &r:bricks)for(int &b:r)b=1;}
void drawBreakout(){
  header("BREAKOUT");tft.setTextSize(1);tft.setTextColor(C_YELLOW);tft.setCursor(258,11);tft.printf("%d",score);
  uint16_t colors[]={C_RED,C_YELLOW,C_GREEN,C_CYAN};
  for(int r=0;r<4;r++)for(int c=0;c<10;c++)if(bricks[r][c])tft.fillRoundRect(8+c*31,42+r*15,27,11,2,colors[r]);
  tft.fillRoundRect(paddleX,211,50,7,3,C_CYAN);tft.fillCircle(ballX,ballY,4,C_WHITE);
  tft.setTextColor(C_WHITE);tft.setCursor(8,224);tft.printf("LIVES %d",lives);
  if(paused)centerText("PAUSED",115,3,C_YELLOW);
  if(gameOver){centerText("GAME OVER",110,2,C_RED);centerText("SELECT RETRY / BACK MENU",137,1,C_WHITE);}
}
void updateBreakout(Input in){
  if(in.back){if(gameOver){screenNow=MENU;return;}paused=!paused;return;}
  if(gameOver){if(in.select||in.tap)resetBreakout();return;}
  if (in.left) paddleX -= 5;
  if (in.right) paddleX += 5;
  if (in.tap) paddleX = in.x - 25;
  paddleX=constrain(paddleX,0,270);if(paused)return;
  ballX+=ballDX;ballY+=ballDY;
  if (ballX < 4 || ballX > 316) ballDX = -ballDX;
  if (ballY < 35) ballDY = -ballDY;
  if(ballY>207&&ballY<220&&ballX>paddleX-3&&ballX<paddleX+53){ballDY=-abs(ballDY);ballDX=(ballX-(paddleX+25))/7;}
  if(ballY>237){lives--;if(lives<=0){gameOver=true;beep(160,300);}else{ballX=160;ballY=170;ballDY=-3;}}
  for(int r=0;r<4;r++)for(int c=0;c<10;c++)if(bricks[r][c]&&ballX>8+c*31&&ballX<35+c*31&&ballY>42+r*15&&ballY<53+r*15){bricks[r][c]=0;ballDY=-ballDY;score+=10;beep(1300,25);}
  bool any=false;for(auto &r:bricks)for(int b:r)if(b)any=true;if(!any){resetBreakout();score+=100;}
  bestScores[1]=max(bestScores[1],score);
}

float birdY=120,birdV=0;int pipeX=330,pipeGap=88,pipeTop=75;bool pipePassed=false;
void resetFlappy(){birdY=120;birdV=0;pipeX=330;pipeTop=random(55,130);pipePassed=false;score=0;gameOver=false;}
void drawFlappy(){
  header("FLAPPY");tft.fillRect(0,31,SW,209,0x001F);
  tft.fillRect(pipeX,31,28,pipeTop,C_GREEN);tft.fillRect(pipeX,pipeTop+pipeGap,28,209-pipeTop-pipeGap,C_GREEN);
  tft.fillCircle(85,(int)birdY,9,C_YELLOW);tft.fillCircle(88,(int)birdY-2,2,C_WHITE);
  tft.setTextColor(C_WHITE);tft.setCursor(270,10);tft.printf("%d",score);
  if(paused)centerText("PAUSED",112,3,C_YELLOW);
  if(gameOver){tft.fillRect(35,91,250,65,C_PANEL);centerText("CRASH!",101,2,C_RED);centerText("SELECT/TAP RETRY  BACK MENU",132,1,C_WHITE);}
}
void updateFlappy(Input in){
  if(in.back){if(gameOver){screenNow=MENU;return;}paused=!paused;return;}
  if(gameOver){if(in.select||in.tap)resetFlappy();return;}
  if(in.select||in.tap){birdV=-4.5;beep(1050,25);}if(paused)return;
  birdV+=0.24;birdY+=birdV;pipeX-=3;
  if(pipeX< -30){pipeX=330;pipeTop=random(48,130);pipePassed=false;}
  if(!pipePassed&&pipeX<76){score++;pipePassed=true;beep(1500,25);}
  if(birdY<39||birdY>231||(pipeX<94&&pipeX>48&&(birdY<pipeTop||birdY>pipeTop+pipeGap))){gameOver=true;beep(150,350);}
  bestScores[2]=max(bestScores[2],score);
}

struct Bubble{int x,y,r,v;bool live;};Bubble bubbles[9];uint32_t bubbleSpawn=0;
void resetBubble(){score=0;gameOver=false;for(auto &b:bubbles)b.live=false;bubbleSpawn=millis();}
void drawBubble(){
  header("BUBBLE POP");tft.setTextColor(C_YELLOW);tft.setCursor(260,11);tft.printf("%d",score);
  for(auto &b:bubbles)if(b.live)tft.fillCircle(b.x,b.y,b.r,C_PINK),tft.drawCircle(b.x,b.y,b.r,C_WHITE);
  tft.setTextColor(C_GREY);tft.setTextSize(1);tft.setCursor(14,225);tft.print("TAP BUBBLES OR SELECT NEAREST");
  if(paused)centerText("PAUSED",112,3,C_YELLOW);
  if(gameOver)centerText("TIME UP - SELECT RETRY",112,2,C_RED);
}
uint32_t bubbleEnd=0;
void updateBubble(Input in){
  if(in.back){if(gameOver){screenNow=MENU;return;}paused=!paused;return;}
  if(gameOver){if(in.select||in.tap)resetBubble(),bubbleEnd=millis()+45000;return;}
  if(!bubbleEnd)bubbleEnd=millis()+45000;
  if(millis()>bubbleEnd){gameOver=true;beep(180,250);return;}if(paused)return;
  if(in.tap||in.select){int tx=in.tap?in.x:160,ty=in.tap?in.y:120;int best=9999,idx=-1;
    for(int i=0;i<9;i++)if(bubbles[i].live){int d=abs(bubbles[i].x-tx)+abs(bubbles[i].y-ty);if(d<best){best=d;idx=i;}}
    if(idx>=0&&best<75){bubbles[idx].live=false;score+=10;beep(1450,35);}
  }
  if(millis()-bubbleSpawn>500){for(auto &b:bubbles)if(!b.live){b={random(18,302),random(55,205),random(10,19),random(1,3),true};bubbleSpawn=millis();break;}}
  for(auto &b:bubbles)if(b.live){b.y-=b.v;if(b.y<35)b.live=false;}
  bestScores[3]=max(bestScores[3],score);
}
void launchSelected(){switch(menuIndex){case 0:resetSnake();enterGame(SNAKE);break;case 1:resetBreakout();enterGame(BREAKOUT);break;case 2:resetFlappy();enterGame(FLAPPY);break;case 3:resetBubble();bubbleEnd=millis()+45000;enterGame(BUBBLE);break;default:screenNow=HELP;break;}}
void setup(){
  pinMode(PIN_LEFT,INPUT_PULLUP);pinMode(PIN_RIGHT,INPUT_PULLUP);pinMode(PIN_SELECT,INPUT_PULLUP);pinMode(PIN_BACK,INPUT_PULLUP);
  pinMode(PIN_BACKLIGHT,OUTPUT);analogWrite(PIN_BACKLIGHT,220);
  pinMode(PIN_BUZZER,OUTPUT);digitalWrite(PIN_BUZZER,LOW);
  Serial.begin(115200);delay(150);
  SPI.begin(12,13,11);
  tft.init(240,320);tft.setRotation(1);tft.fillScreen(C_BG);
  touch.begin();touch.setRotation(0);
  pinMode(PIN_SD_CS,OUTPUT);digitalWrite(PIN_SD_CS,HIGH);
  sdReady=SD.begin(PIN_SD_CS,SPI,10000000);
  randomSeed(analogRead(4)+micros());
  drawMenu();beep(1300,70);delay(90);beep(1700,70);
}
void loop(){
  Input in=readInput();
  if(screenNow==MENU){
    if(in.left){menuIndex=(menuIndex+4)%5;beep();}
    if(in.right){menuIndex=(menuIndex+1)%5;beep();}
    if(in.tap){if(in.y>=57&&in.y<222){menuIndex=constrain((in.y-57)/33,0,4);launchSelected();}else if(in.y>215)menuIndex=4;}
    if(in.select)launchSelected();
    if(in.back){menuIndex=0;beep();}
    if(millis()-lastFrame>80){drawMenu();lastFrame=millis();}
  }else if(screenNow==HELP){
    if(in.back||in.select||in.tap){screenNow=MENU;drawMenu();}
  }else{
    if(millis()-lastFrame>25){
      if(screenNow==SNAKE){updateSnake(in);drawSnake();}
      else if(screenNow==BREAKOUT){updateBreakout(in);drawBreakout();}
      else if(screenNow==FLAPPY){updateFlappy(in);drawFlappy();}
      else if(screenNow==BUBBLE){updateBubble(in);drawBubble();}
      lastFrame=millis();
    }
  }
  delay(4);
}