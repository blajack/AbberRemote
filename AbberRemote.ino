// ABBER Remote 1.0 RC1 • M5StickC Plus2 + CC1101, 433.92 MHz
// Arduino ESP32 3.x, M5GFX 0.3.2, SmartRC-CC1101-Driver-Lib 3.0.2
// CC1101: 3V3, GND, SCK 0, MISO 33, MOSI 32, CS 26, GDO0 25.
// Коротко A/B — действие на экране. Долго A — СТОП, B — далее. Вместе — к смыву.
// Tap A/B: displayed action. Hold A: STOP. Hold B: next. Both: home.
#include <M5GFX.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <esp32-hal-rmt.h>
constexpr unsigned SCREEN_MS = 30000;
M5GFX lcd;
int page = 0;
bool ready = false, asleep = false, notice = false;
uint32_t activity = 0, lastSent = 0, lockMs = 0, noticeAt = 0;

#include <stdint.h>
// Записи пульта. У каждой команды свой индекс.
// Literal captures. One ID per physical command.
enum Action : uint8_t {
  BIG,
  SMALL,
  LID,
  SEAT,
  REAR,
  FRONT,
  CHILD,
  STOP_ALL,
  DRY,
  LIGHT,
  HEAT_SEAT,
  HEAT_WATER,
  HEAT_AIR,
  PRESS_UP,
  PRESS_DOWN,
  NEARER,
  FARTHER,
  USER1,
  USER2,
  COUNT
};
struct Command {
  const char *label;
  uint64_t frame;
  uint32_t cooldown;
};
// Индекс совпадает с Action. Последний столбец задаёт паузу после передачи в мс.
// Rows follow Action order. The last field sets the post-send delay in ms.
constexpr Command commands[] = {
    {"Большой", 0x4A51C40ECCC406ULL, 3000}, {"Малый", 0x4A51440ECCC47AULL, 3000},
    {"Крышка", 0x4A51D80ECCCC01ULL, 2200},  {"Сиденье", 0x4A51580ECCCC7EULL, 2200},
    {"Заднее", 0x4A51800A8C8818ULL, 1200},  {"Женское", 0x4A51400EC0C07FULL, 1200},
    {"Детский", 0x4A51200ECCC446ULL, 1200}, {"СТОП", 0x4A51000A8C8868ULL, 0},
    {"Сушка", 0x4A51C00A8C8838ULL, 1200},   {"Свет/массаж", 0x4A51D00A8C8838ULL, 900},
    {"Сиденье", 0x4A51900E00C05FULL, 650},  {"Вода", 0x4A51100280C05DULL, 650},
    {"Воздух", 0x4A51500A80005DULL, 650},   {"Сильнее", 0x4A51040ECCCC5AULL, 650},
    {"Слабее", 0x4A51840ECCC43AULL, 650},   {"Ближе", 0x4A51B00A8C8804ULL, 650},
    {"Дальше", 0x4A51700A848844ULL, 650},   {"Профиль 1", 0x4A51240ECCCC46ULL, 900},
    {"Профиль 2", 0x4A51A40ECCCC26ULL, 900}};
static_assert(sizeof(commands) / sizeof(commands[0]) == COUNT, "Action count");
struct Page {
  const char *title;
  Action a, b;
};
// Слева кнопка A, справа B. СТОП доступен и по удержанию A.
// Left is A, right is B. Hold A for STOP from any page.
constexpr Page pages[] = {{"Смыв", BIG, SMALL},          {"Крышка", LID, SEAT},
                          {"Омывание", REAR, FRONT},     {"Детский", CHILD, STOP_ALL},
                          {"Комфорт", DRY, LIGHT},       {"Нагрев", HEAT_SEAT, HEAT_WATER},
                          {"Обдув", HEAT_AIR, STOP_ALL}, {"Напор", PRESS_UP, PRESS_DOWN},
                          {"Сопло", NEARER, FARTHER},    {"Профили", USER1, USER2}};
constexpr int PAGE_COUNT = sizeof(pages) / sizeof(pages[0]);
// Номер записи не указывает температуру или измеренный уровень.
// Index is a capture number, never a temperature or a measured level.
constexpr uint64_t variants[3][4] = {
    {0x4A51900E00C05FULL, 0x4A51900E40C05FULL, 0x4A51900EC0C03FULL, 0x4A51900E80C03FULL},
    {0x4A51100280C05DULL, 0x4A51100680C05FULL, 0x4A51100A80C05DULL, 0},
    {0x4A51500A80005DULL, 0x4A51500A80C05DULL, 0x4A51500A80805DULL, 0}};
uint8_t cursorTx[3] = {};
int variantCount(int id) {
  return id == HEAT_SEAT ? 4 : (id == HEAT_WATER || id == HEAT_AIR ? 3 : 1);
}
uint64_t frameFor(int id) {
  if (variantCount(id) == 1)
    return commands[id].frame;
  return variants[id - HEAT_SEAT][cursorTx[id - HEAT_SEAT]];
}
void advanceCapture(int id) {
  if (variantCount(id) > 1) {
    auto &index = cursorTx[id - HEAT_SEAT];
    index = (index + 1) % variantCount(id);
  }
}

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
                   CORAL = 0xFBEF;
M5Canvas ui(&lcd);
void label(const char *s, int x, int y, uint16_t color, bool latin = false) {
  ui.setTextColor(color);
  if (latin)
    ui.setFont(&fonts::Font2);
  else
    ui.setFont(&fonts::efontCN_16);
  ui.drawString(s, x, y);
}
// Рисуем пиктограммы простыми фигурами без внешних файлов.
// Draw icons with primitives so the sketch needs no asset files.
void icon(int id, int x, uint16_t c, uint16_t paper) {
  constexpr int y = 56;
  if (id <= SMALL) {
    int r = id == BIG ? 13 : 9;
    ui.fillTriangle(x, 65 - 2 * r, x - r + 1, 60, x + r - 1, 60, c);
    ui.fillCircle(x, 61, r, c);
    ui.fillCircle(x - r / 3, 63, r / 4, paper);
  } else if (id == LID || id == SEAT) {
    ui.fillRoundRect(x - 17, 62, 34, 6, 3, c);
    if (id == SEAT) {
      ui.fillEllipse(x, 51, 15, 8, c);
      ui.fillEllipse(x, 51, 9, 4, paper);
    } else
      for (int i = 0; i < 4; i++)
        ui.drawLine(x - 15 + i, 57, x + 8 + i, 39, c);
  } else if (id == REAR || id == FRONT) {
    ui.fillRoundRect(x - 15, 65, 30, 4, 2, c);
    for (int i = -1; i <= 1; i++)
      for (int j = 1; j <= 4; j++)
        ui.fillCircle(x + i * (4 + j * 2), 65 - 5 * j + (i ? 4 : 0), 1 + (j == 4), c);
    ui.fillCircle(x + (id == FRONT ? 14 : -14), 39, 3, c);
  } else if (id == CHILD) {
    ui.fillCircle(x, y, 14, c);
    ui.fillCircle(x, y, 11, paper);
    for (int i : {-5, 5})
      ui.fillCircle(x + i, y - 3, 2, c);
    ui.drawLine(x - 4, y + 3, x, y + 6, c);
    ui.drawLine(x, y + 6, x + 4, y + 3, c);
  } else if (id == STOP_ALL)
    ui.fillRoundRect(x - 12, 44, 24, 24, 5, c);
  else if (id == DRY) {
    for (int i = 0; i < 3; i++) {
      int a = x - 8 + i * 8;
      for (int j = -1; j <= 1; j++) {
        ui.drawLine(a + j, 69, a - 3 + j, 59, c);
        ui.drawLine(a - 3 + j, 59, a + 2 + j, 51, c);
        ui.drawLine(a + 2 + j, 51, a + j, 43, c);
      }
    }
  } else if (id == LIGHT) {
    ui.fillCircle(x, y, 8, c);
    for (int a = -1; a <= 1; a++)
      for (int b = -1; b <= 1; b++)
        if (a || b)
          ui.fillCircle(x + a * (b ? 11 : 15), y + b * (a ? 11 : 15), 2, c);
  } else if (id >= HEAT_SEAT && id <= HEAT_AIR) {
    ui.fillRoundRect(x - 4, 39, 9, 25, 4, c);
    ui.fillCircle(x, 64, 8, c);
    ui.fillRect(x - 1, 43, 3, 13, paper);
    for (int i = 0; i < 3; i++)
      ui.fillRect(x + 8, 43 + i * 6, 6, 2, c);
  } else if (id == PRESS_UP || id == PRESS_DOWN) {
    ui.fillRect(x - 13, 54, 27, 5, c);
    if (id == PRESS_UP)
      ui.fillRect(x - 2, 43, 5, 27, c);
  } else if (id == NEARER || id == FARTHER) {
    int d = id == NEARER ? 1 : -1;
    ui.fillRect(x - 2, 44, 5, 24, c);
    ui.fillTriangle(x, y + 15 * d, x - 11, y + 2 * d, x + 11, y + 2 * d, c);
  } else {
    ui.fillCircle(x, 49, 7, c);
    ui.fillRoundRect(x - 13, 59, 26, 12, 6, c);
  }
}
void card(int x, int key, int id, bool active) {
  uint16_t accent = id == STOP_ALL ? CORAL : (key == 1 ? AQUA : SKY);
  uint16_t ink = active ? BG : accent, paper = active ? accent : PANEL;
  ui.fillRoundRect(x, 29, 111, 78, 11, paper);
  ui.fillRoundRect(x + 7, 36, 21, 21, 6, ink);
  label(key == 1 ? "A" : "B", x + 17, 46, paper, true);
  icon(id, x + 55, ink, paper);
  label(commands[id].label, x + 55, 90, active ? BG : 0xFFFF);
}
// Собираем кадр в памяти и выводим его целиком.
// Compose the screen in RAM and push the finished frame.
void paint(int highlight = 0, const char *msg = nullptr, bool slide = false) {
  ui.fillScreen(BG);
  ui.setTextDatum(middle_center);
  const auto &p = pages[page];
  label("ABBER", 31, 13, 0xFFFF, true);
  label(p.title, 119, 13, 0xFFFF);
  ui.fillCircle(186, 13, 3, ready ? AQUA : CORAL);

  ui.drawRoundRect(198, 7, 30, 13, 3, SOFT);
  ui.fillRect(228, 11, 2, 5, SOFT);
  // Оценка напряжения батареи по делителю 2:1 на GPIO38.
  // Approximate cell voltage using the onboard 2:1 divider on GPIO38.
  int mv = 2 * int(analogReadMilliVolts(38));
  if (mv > 2700)
    ui.fillRect(201, 10, constrain(mv - 3300, 0, 900) * 24 / 900, 7, mv < 3500 ? CORAL : AQUA);
  {
    card(6, 1, p.a, highlight == 1);
    card(123, 2, p.b, highlight == 2);
    if (msg)
      label(msg, 120, 121, ready ? AQUA : CORAL);
    else {
      for (int i = 1; i <= PAGE_COUNT; i++)
        ui.fillRoundRect(9 + (i - 1) * 13, 119, 10, 4, 2, i == page + 1 ? AQUA : PANEL);
      label("Удерж. B", 181, 121, SOFT);
    }
  }
  if (slide) {
    for (int dx : {86, 41, 16, 5}) {
      ui.pushSprite(dx, 0);
      delay(10);
    }
  }
  ui.pushSprite(0, 0);
}

void wake() {
  activity = millis();
  if (asleep) {
    asleep = false;
    lcd.setBrightness(110);
    paint();
  }
}
void inform(const char *msg, int key = 0) {
  wake();
  notice = true;
  noticeAt = millis();
  paint(key, msg);
}
// СТОП обходит задержку. Меняем номер образца только после успешной отправки.
// STOP bypasses the cooldown. Advance a preset only after a successful send.
int sendAction(int id) {
  if (!ready || id < 0 || id >= COUNT)
    return -1;
  if (id != STOP_ALL && millis() - lastSent < lockMs) {
    inform("Подождите");
    return 0;
  }
  int key = (pages[page].a == id ? 1 : (pages[page].b == id ? 2 : 0));
  inform("Передача...", key);
  if (!transmit(frameFor(id))) {
    inform("Ошибка передачи");
    return -1;
  }
  lastSent = millis();
  lockMs = commands[id].cooldown;
  if (variantCount(id) > 1) {
    char s[48];
    snprintf(s, sizeof s, "Образец %d/%d", 1 + cursorTx[id - HEAT_SEAT], variantCount(id));
    inform(s, key);
    advanceCapture(id);
  } else
    inform(id == STOP_ALL ? "СТОП отправлен" : "Команда отправлена", key);
  return 1;
}
void nextPage() {
  page = (page + 1) % PAGE_COUNT;
  notice = false;
  paint(0, nullptr, true);
}
// Фильтруем дребезг 32 мс. Короткое нажатие срабатывает при отпускании.
// Debounce for 32 ms. Dispatch taps on release so holds never send a second command.
void buttons() {
  static int raw = -1, stable = -1, held = 0;
  static bool armed = false;
  static uint32_t changed = 0, down = 0;
  uint32_t now = millis();
  int v = (!digitalRead(37)) | ((!digitalRead(39)) << 1);
  if (raw != v) {
    changed = now;
    raw = v;
  }
  if (now - changed < 32)
    return;
  if (v != stable) {
    stable = v;
    bool sleeping = asleep;
    if (v)
      wake();
    if (!v) {
      int tap = held;
      held = 0;
      armed = true;
      if (tap == 1 || tap == 2) {
        sendAction(tap == 1 ? pages[page].a : pages[page].b);
      } else if (tap == 3) {
        page = 0;
        inform("Смыв");
      }
    } else if (v == 3 && (armed || held == 1 || held == 2)) {
      armed = false;
      held = 3;
      down = now;
      inform("К смыву");
    } else if (armed) {
      armed = false;
      if (sleeping && v == 2)
        return;
      held = v;
      down = now;
      // При пробуждении кнопка A отправляет только СТОП при удержании.
      // On wake, only a long A press can send STOP.
      if (sleeping && v == 1)
        held = 4;
      if (!sleeping)
        paint(v, v == 1 ? "Удерж. A для СТОП" : "Удерж. B для меню");
    } else if (held != 3) {
      held = 0;
    }
  }
  if (held && stable) {
    uint32_t age = now - down;
    if ((held == 1 || held == 4) && age >= 650) {
      held = 0;
      sendAction(STOP_ALL);
    } else if (held == 2 && age >= 550) {
      held = 0;
      nextPage();
    }
  }
}
// GPIO4 удерживает питание. Кнопки A и B активны при низком уровне.
// GPIO4 keeps power on. Buttons A and B are active low.
void setup() {
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  Serial.begin(115200);
  pinMode(37, INPUT);
  pinMode(39, INPUT);
  lcd.init();
  lcd.setRotation(1);
  lcd.setBrightness(110);
  ui.setColorDepth(16);
  if (!ui.createSprite(240, 135)) {
    Serial.println("No screen buffer");
    return;
  }
  paint(0, "Проверка связи");
  ready = initRadio();
  Serial.println(ready ? "CC1101 READY" : "CC1101 / RMT ERROR");
  inform(ready ? "Удерж. B для меню" : "Ошибка радио");
}
// Через 30 секунд выключаем только подсветку.
// After 30 seconds, turn off only the backlight.
void loop() {
  delay(5);
  if (!ready)
    return;
  buttons();
  if (notice && millis() - noticeAt > 1450) {
    notice = false;
    paint();
  }
  if (!asleep && millis() - activity > SCREEN_MS) {
    asleep = true;
    lcd.setBrightness(0);
  }
}
