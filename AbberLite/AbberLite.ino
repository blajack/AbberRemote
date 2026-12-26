// ABBER Lite 1.0 | M5StickC Plus2 + CC1101 | 433.92 MHz
// Arduino ESP32 3.x | M5GFX 0.3.2 | SmartRC-CC1101-Driver-Lib 3.0.2
// Вверху B, внизу C, в центре A. При обратном расположении поменяйте TOP и BOTTOM местами.
// B on top, C below, A on the front. Swap TOP and BOTTOM if your orientation differs.
// CC1101: 3V3, GND, SCK 0, MISO 33, MOSI 32, CSN 26, GDO0 25.
#include <M5GFX.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <esp32-hal-rmt.h>
constexpr int TOP = 39, BOTTOM = 35, CENTER = 37;
constexpr uint32_t HOLD_MS = 650, DEBOUNCE_MS = 32;
M5GFX lcd;
enum Action : uint8_t { FLUSH_ECO, WASH_REAR, DRY, HALT, MORE, LESS, CLOSER, FARTHER };
struct Command {
  const char *title;
  uint64_t frame;
  uint32_t cooldown;
};
// Левая и правая карточки каждой страницы образуют пару. Пакеты передаются целиком.
// Each pair represents left and right on one page. Use the complete captured frames.
constexpr Command cmd[] = {
    {"Малый смыв", 0x4A51440ECCC47AULL, 3000}, {"Мытьё попы", 0x4A51800A8C8818ULL, 1200},
    {"Сушка", 0x4A51C00A8C8838ULL, 1200},      {"Стоп", 0x4A51000A8C8868ULL, 0},
    {"Больше", 0x4A51040ECCCC5AULL, 650},      {"Меньше", 0x4A51840ECCC43AULL, 650},
    {"Ближе", 0x4A51B00A8C8804ULL, 650},       {"Дальше", 0x4A51700A848844ULL, 650}};
constexpr const char *titles[] = {"Гигиена", "Сушка", "Напор", "Сопло"};
constexpr int N = sizeof(titles) / sizeof(titles[0]);
static_assert(sizeof(cmd) / sizeof(cmd[0]) == 2 * N, "Two actions per page");
constexpr int DATA_PIN = 25, REPEATS = 4;
auto &radio = ELECHOUSE_cc1101;
rmt_data_t wave[57 * REPEATS];

// Старший бит первым. Один такт RMT равен 1 мкс. После 56 бит идёт завершающий импульс.
// Send bit 55 first. Each RMT tick is 1 us. Append one end pulse after 56 data bits.
void buildWave(uint64_t frame) {
  int n = 0;
  for (int k = 0; k < REPEATS; ++k) {
    for (int bit = 55; bit >= 0; --bit) {
      bool one = (frame >> bit) & 1ULL;
      auto &p = wave[n++];
      p.level0 = 1;
      p.duration0 = one ? 750 : 250;
      p.level1 = 0;
      p.duration1 = one ? 250 : 750;
    }
    auto &stop = wave[n++];
    stop.level0 = 1;
    stop.duration0 = 250;
    stop.level1 = 0;
    stop.duration1 = 6940;
  }
}

// Порядок выводов SPI — SCK, MISO, MOSI, CSN. Сначала запускаем SPI через Init().
// SPI order is SCK, MISO, MOSI, CSN. Init() starts SPI before the chip check.
bool initRadio() {
  radio.setSpiPin(0, 33, 32, 26);
  radio.setGDO0(DATA_PIN);
  radio.Init();
  if (!radio.getCC1101())
    return false;
  radio.setCCMode(false);
  radio.setModulation(2);
  radio.setMHZ(433.92);
  radio.setSyncMode(0);
  radio.setPA(0);
  radio.setSidle();
  // GDO0 is high impedance in idle and carries async TX data.
  // GDO0: высокий импеданс в ожидании, вход данных в асинхронном TX.
  radio.SpiWriteReg(CC1101_IOCFG0, 0x2E);
  if (!rmtInit(DATA_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000))
    return false;
  if (!rmtSetEOT(DATA_PIN, 0))
    return false;
  rmt_data_t quiet = {};
  quiet.duration0 = 100;
  quiet.duration1 = 100;
  return rmtWrite(DATA_PIN, &quiet, 1, 50);
}

// Успех означает, что ESP32 закончил передачу. Ответ от унитаза не ожидается.
// Success means local transmission completed. There is no appliance acknowledgement.
bool transmit(uint64_t frame) {
  buildWave(frame);
  if (!radio.getCC1101())
    return false;
  radio.SetTx();
  delay(3);
  bool tx = (radio.SpiReadStatus(CC1101_MARCSTATE) & 31) == 0x13;
  bool ok = tx && rmtWrite(DATA_PIN, wave, 57 * REPEATS, 500);
  radio.setSidle();
  Serial.printf("TX %014llX  %s\n", (unsigned long long)frame, ok ? "SENT" : "ERROR");
  return ok;
}

constexpr uint16_t BG = 0x0863, PANEL = 0x1106, AQUA = 0x47DB, SKY = 0x651F, SOFT = 0x9D77,
                   CORAL = 0xFBEE;
M5Canvas ui(&lcd);
int page = 0;
bool ready = false, dim = false, notice = false;
uint32_t activity = 0, noticeTime = 0, lastTx = 0, cooldown = 0;
void textAt(const char *s, int x, int y, uint16_t c, bool ascii = false) {
  ui.setTextColor(c);
  if (ascii)
    ui.setFont(&fonts::Font2);
  else
    ui.setFont(&fonts::efontCN_16);
  ui.drawString(s, x, y);
}
void stroke(int x, int y, int a, int b, uint16_t c) {
  ui.drawLine(x, y, a, b, c);
  ui.drawLine(x, y + 1, a, b + 1, c);
}
// Струи разной высоты и знак силы напора. / Jet height and +/- show pressure direction.
void pressure(int x, bool strong, uint16_t c) {
  ui.fillRoundRect(x - 15, 71, 30, 4, 2, c);
  for (int i = -1; i <= 1; i++) {
    int h = (strong ? 24 : 12) - (i ? 5 : 0), dx = i * (strong ? 11 : 7);
    stroke(x + 4 * i, 67, x + dx, 67 - h, c);
    ui.fillCircle(x + dx + i, 62 - h, strong ? 2 : 1, c);
  }
  ui.fillRect(x + 19, 47, 15, 3, c);
  if (strong)
    ui.fillRect(x + 25, 41, 3, 15, c);
}
// Форсунка под углом, капли и стрелка вдоль направляющей.
// Angled nozzle, spray holes and a direction arrow parallel to the wand.
void nozzle(int x, bool near, uint16_t c, uint16_t bg) {
  ui.fillTriangle(x - 19, 61, x + 16, 41, x + 21, 50, c);
  ui.fillTriangle(x - 19, 61, x - 14, 70, x + 21, 50, c);
  stroke(x - 5, 58, x + 17, 45, bg);
  stroke(x - 4, 59, x + 18, 46, bg);
  for (int i = 0; i < 2; i++) {
    int a = x - 13 + 7 * i, b = 63 - 4 * i;
    ui.fillCircle(a, b, 2, bg);
    for (int j = 0; j < 3; j++)
      ui.fillCircle(a - 4 - j * 3, b - 7 - j * 5, 1, c);
  }
  int d = near ? -1 : 1;
  int endX = x + 7 + 15 * d, endY = 66 - 9 * d;
  stroke(x + 7 - 15 * d, 66 + 9 * d, endX, endY, c);
  ui.fillTriangle(endX, endY, endX - 9 * d, endY + 1 * d, endX - 5 * d, endY + 9 * d, c);
}
void drawIcon(int id, int x, uint16_t ink, uint16_t paper) {
  switch (id) {
  case FLUSH_ECO:
    ui.fillTriangle(x, 37, x - 12, 60, x + 12, 60, ink);
    ui.fillCircle(x, 60, 12, ink);
    ui.fillCircle(x - 4, 63, 3, paper);
    break;
  case WASH_REAR:
    for (int i : {-1, 1}) {
      ui.fillCircle(x + i * 7, 46, 10, ink);
      ui.fillCircle(x + i * 7, 45, 8, paper);
      for (int j = 0; j < 3; j++)
        ui.fillCircle(x + i * (4 + j * 4), 62 + j * 4, 1, ink);
    }
    ui.fillRect(x - 18, 34, 36, 11, paper);
    ui.fillRect(x - 7, 43, 15, 7, paper);
    for (int j = 0; j < 4; j++)
      ui.fillCircle(x, 60 + j * 5, 1, ink);
    break;
  case DRY:
    for (int i = 0; i < 3; i++) {
      int b = 54 + i * 9;
      stroke(x - 17, b, x - 10, b - 6, ink);
      stroke(x - 10, b - 6, x + 10, b - 6, ink);
      stroke(x + 10, b - 6, x + 17, b - 12, ink);
    }
    break;
  case HALT:
    ui.fillRoundRect(x - 14, 42, 28, 28, 6, ink);
    break;
  case MORE:
  case LESS:
    pressure(x - 5, id == MORE, ink);
    break;
  default:
    nozzle(x, id == CLOSER, ink, paper);
  }
}
void card(int x, int id, bool chosen) {
  uint16_t accent = id == HALT ? CORAL : (id % 2 ? SKY : AQUA);
  uint16_t paper = chosen ? accent : PANEL, ink = chosen ? BG : accent;
  ui.fillRoundRect(x, 28, 111, 80, 11, paper);
  // Метка показывает расположение боковой кнопки. / Marker indicates the side button.
  int y = id % 2 ? 47 : 38;
  int d = id % 2 ? -1 : 1;
  ui.fillTriangle(x + 13, y, x + 8, y + 6 * d, x + 18, y + 6 * d, ink);
  drawIcon(id, x + 55, ink, paper);
  textAt(cmd[id].title, x + 55, 91, chosen ? BG : 0xFFFF);
}
void paint(int highlight = -1, const char *status = nullptr) {
  ui.fillScreen(BG);
  ui.setTextDatum(middle_center);
  textAt("ABBER", 32, 13, 0xFFFF, true);
  textAt(titles[page], 120, 13, 0xFFFF);
  ui.fillCircle(187, 13, 3, ready ? AQUA : CORAL);
  ui.drawRoundRect(198, 7, 30, 13, 3, SOFT);
  ui.fillRect(228, 11, 2, 5, SOFT);
  int mv = 2 * int(analogReadMilliVolts(38));
  if (mv > 3300)
    ui.fillRect(201, 10, constrain(mv - 3300, 0, 900) * 24 / 900, 7, mv < 3500 ? CORAL : AQUA);
  card(6, page * 2, highlight == page * 2);
  card(123, page * 2 + 1, highlight == page * 2 + 1);
  if (status)
    textAt(status, 120, 121, highlight == HALT || !ready ? CORAL : AQUA);
  else {
    for (int i = 0; i < N; i++)
      ui.fillRoundRect(10 + i * 17, 119, 13, 4, 2, i == page ? AQUA : PANEL);
    textAt("Держи A: СТОП", 161, 121, SOFT);
  }
  ui.pushSprite(0, 0);
}
void brighten() {
  activity = millis();
  if (dim) {
    lcd.setBrightness(110);
    dim = false;
  }
}
void message(int id, const char *s) {
  brighten();
  notice = true;
  noticeTime = millis();
  paint(id, s);
}
void sendCommand(int id) {
  if (id != HALT && millis() - lastTx < cooldown) {
    message(-1, "Подождите");
    return;
  }
  message(id, id == HALT ? "СТОП" : "Передача...");
  if (!transmit(cmd[id].frame)) {
    message(-1, "Ошибка передачи");
    return;
  }
  lastTx = millis();
  cooldown = cmd[id].cooldown;
  message(id, id == HALT ? "СТОП отправлен" : "Отправлено");
}
// После включения ждём отпускания всех кнопок. Удержание C не отправляет команду.
// Arm only after all keys are released. Holding the power key never sends an action.
void buttons() {
  static int raw = -1, stable = -1, pending = 0;
  static bool armed = false;
  static uint32_t changed = 0, down = 0;
  uint32_t now = millis();
  int v = (!digitalRead(TOP)) | ((!digitalRead(BOTTOM)) << 1) | ((!digitalRead(CENTER)) << 2);
  if (raw != v) {
    raw = v;
    changed = now;
  }
  if (now - changed < DEBOUNCE_MS)
    return;
  if (v != stable) {
    stable = v;
    if (!v) {
      int tap = pending;
      pending = 0;
      armed = true;
      if (tap == 4) {
        if (changed - down >= HOLD_MS)
          sendCommand(HALT);
        else {
          page = (page + 1) % N;
          notice = false;
          paint();
        }
      } else if ((tap == 1 || tap == 2) && changed - down < 1100) {
        sendCommand(page * 2 + tap - 1);
      } else if (tap)
        paint();
    } else {
      brighten();
      notice = false;
      if (armed && (v == 1 || v == 2 || v == 4)) {
        pending = v;
        down = changed;
        if (v == 4)
          paint(-1, "Далее / СТОП");
        else
          paint(page * 2 + v - 1);
      } else {
        pending = 0;
        paint();
      }
      armed = false;
    }
  }
  if (pending == 4 && v == 4 && now - down >= HOLD_MS) {
    pending = 0;
    sendCommand(HALT);
  }
  if ((pending == 1 || pending == 2) && now - down >= 1100) {
    pending = 0;
    message(-1, "Отмена");
  }
}
void setup() {
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  Serial.begin(115200);
  for (int pin : {TOP, BOTTOM, CENTER})
    pinMode(pin, INPUT);
  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(110);
  ui.setColorDepth(16);
  if (!ui.createSprite(240, 135)) {
    Serial.println("No screen buffer");
    return;
  }
  paint(-1, "Проверка связи");
  ready = initRadio();
  Serial.println(ready ? "ABBER Lite READY" : "CC1101 / RMT ERROR");
  message(-1, ready ? "A: смена экрана" : "Ошибка радио");
}
void loop() {
  delay(5);
  if (!ready)
    return;
  buttons();
  if (notice && millis() - noticeTime > 1050) {
    notice = false;
    paint();
  }
  // Приглушаем экран, сохраняя действие первого нажатия. / Dim without consuming the next tap.
  if (!dim && millis() - activity > 30000) {
    lcd.setBrightness(16);
    dim = true;
  }
}
