#pragma once
// CC1101 26 MHz, write-only SPI mode 0. / SPI только на запись, режим 0.
// HAT: 3V3, GND, G0 -> SCK, G26 -> CSn, G25 -> MOSI. SO/GDO0/GDO2 open.
namespace Radio3 {
constexpr int CS=26, CLK=0, SI=25;
constexpr uint8_t SIZE=63;
inline void byteOut(uint8_t b) {
  for (int i=7; i>=0; --i) {
    digitalWrite(SI,(b>>i)&1);
    delayMicroseconds(1);
    digitalWrite(CLK,HIGH);
    delayMicroseconds(1);
    digitalWrite(CLK,LOW);
  }
}
inline void writeBus(uint8_t header, const uint8_t *data=nullptr, int count=0) {
  digitalWrite(CS,LOW);
  // No SO feedback. Conservative delay, not a readiness check.
  // Без SO ждём с запасом, готовность проверить нельзя.
  delayMicroseconds(200);
  byteOut(header);
  for (int i=0;i<count;i++) byteOut(data[i]);
  digitalWrite(CS,HIGH);
  delayMicroseconds(5);
}
// Optional SO -> 4.7k -> SI. Never short both pins.
// Для диагностики SO подключается к SI только через 4,7 кОм.
inline uint8_t readOne(uint8_t header) {
  digitalWrite(CS,LOW);
  delayMicroseconds(200);
  byteOut(header);
  pinMode(SI,INPUT_PULLDOWN);
  uint8_t value=0;
  for(int i=0;i<8;i++){
    delayMicroseconds(5);
    digitalWrite(CLK,HIGH);
    delayMicroseconds(3);
    value=(value<<1)|digitalRead(SI);
    digitalWrite(CLK,LOW);
  }
  digitalWrite(CS,HIGH);
  pinMode(SI,OUTPUT);
  digitalWrite(SI,LOW);
  return value;
}
inline bool probe(){
  auto version=readOne(0xF1);
  auto freq=readOne(0x8E);
  auto mode=readOne(0x92);
  auto offset=readOne(0x8C);
  Serial.printf("VER=%02X FREQ1=%02X MODE=%02X OFFSET=%02X\n",version,freq,mode,offset);
  return version && version!=255 && freq==0xB0 && mode==0x30 && offset==35;
}
inline void begin() {
  pinMode(CS,OUTPUT); digitalWrite(CS,HIGH);
  pinMode(CLK,OUTPUT); digitalWrite(CLK,HIGH);
  pinMode(SI,OUTPUT); digitalWrite(SI,LOW);
  delay(5);
  digitalWrite(CS,LOW); delayMicroseconds(10);
  digitalWrite(CS,HIGH); delayMicroseconds(60);
  digitalWrite(CS,LOW); delay(3);
  digitalWrite(CLK,LOW); delayMicroseconds(5);
  byteOut(0x30); // SRES
  delay(3); digitalWrite(CS,HIGH); delay(2);
  // 433.92 MHz, fixed packet, no sync/preamble/CRC/whitening.
  // Фиксированная длина без добавочных битов. Кварц 26 МГц.
  const uint8_t cfg[][2]={
    {0x00,0x2E},{0x02,0x2E},{0x06,SIZE},{0x07,0},{0x08,0},
    {0x0B,0x06},{0x0C,35},{0x0D,0x10},{0x0E,0xB0},{0x0F,0x71},
    {0x10,0x87},{0x11,0x43},{0x12,0x30}, // OOK 4004.48 bps
    {0x17,0},{0x18,0x18},{0x22,0x11}, // TX -> IDLE, autocal, PA index 1
    {0x23,0xE9},{0x24,0x2A},{0x25,0},{0x26,0x1F},
    {0x2C,0x81},{0x2D,0x35},{0x2E,0x09}
  };
  for (auto &p:cfg) writeBus(p[0], &p[1], 1);
  const uint8_t pa[]={0,0x60}; // off / approx. 0 dBm
  writeBus(0x7E,pa,2);
}
// Two 252-bit frames. / Два кадра по 252 бита. 0 = 1000, 1 = 1110.
inline void encode(uint64_t frame, uint8_t *out) {
  for(int i=0;i<SIZE;i++) out[i]=0;
  for(int k=0;k<2;k++) {
    for(int i=0;i<=56;i++) {
      const int pos=252*k+4*i;
      const bool one=i<56 && ((frame>>(55-i))&1ULL);
      out[pos/8] |= (one?0xE:0x8) << (4-pos%8);
    }
    // Final high tick + 27 low ticks. / Завершение: импульс и пауза 6,74 мс.
  }
}
inline int send(uint64_t frame) {
  bool feedback=probe();
  bool good=true;
  uint8_t data[SIZE];
  encode(frame,data);
  for(int i=0;i<2;i++) {
    writeBus(0x36); // SIDLE
    delayMicroseconds(200);
    writeBus(0x3B); // SFTX
    writeBus(0x7F,data,SIZE);
    writeBus(0x35); // STX
    delay(4);
    if(feedback){
      uint8_t state=readOne(0xF5)&31;
      uint8_t n=readOne(0xFA);
      Serial.printf("TX MARCSTATE=%02X TXBYTES=%02X\n",state,n);
      good &= state==0x13 && n>0 && n<=SIZE;
    }
    delay(125); // 125.86 ms + calibration and margin / запас на калибровку
  }
  if(feedback){
    uint8_t left=readOne(0xFA);
    Serial.printf("END TXBYTES=%02X\n",left);
    good &= left==0;
  }
  writeBus(0x36);
  return feedback ? (good ? 1 : -1) : 0;
}
}
