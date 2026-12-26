# ABBER AC1117S · 433.92 MHz

[Русский](README.md) · [English](README.en.md) · [CSV](commands.csv)

**RU** — Номера экранов и кнопки в таблице и CSV относятся к полной версии. [Управление Lite](README.md) использует восемь тех же пакетов. Каждая строка показывает первый пакет для кнопки. В CSV все 26 вариантов, включая дополнительные образцы нагрева. Поле B3 выделено для поиска. Передавайте все семь байтов, включая ведущие нули. Экран и кнопка указаны в первом столбце. STOP также доступен по удержанию A.

**EN** — Screen and key identifiers here and in the CSV refer to the full sketch. [Lite controls](README.en.md) reuse eight of the same frames. Each row shows the first frame for an action. The CSV contains all 26 variants, including extra heating samples. B3 identifies the action in these captures. Send all seven bytes, preserving leading zeros. The first column gives the page and button. Holding A also sends STOP.

| UI | Функция | Action | C++ | B3 | HEX · 56 bit | Status |
|---|---|---|---|---|---|---|
| 1A | Большой смыв | Full flush | `BIG` | `C4` | `4A51C40ECCC406` | tested |
| 1B | Малый смыв | Small flush | `SMALL` | `44` | `4A51440ECCC47A` | tested |
| 2A | Крышка | Toggle lid | `LID` | `D8` | `4A51D80ECCCC01` | inferred |
| 2B | Стульчак | Toggle seat | `SEAT` | `58` | `4A51580ECCCC7E` | inferred |
| 3A | Заднее омывание | Rear wash | `REAR` | `80` | `4A51800A8C8818` | captured |
| 3B | Женское омывание | Front wash | `FRONT` | `40` | `4A51400EC0C07F` | captured |
| 4A | Детский режим | Child mode | `CHILD` | `20` | `4A51200ECCC446` | captured |
| 4B | Стоп | Stop | `STOP_ALL` | `00` | `4A51000A8C8868` | captured |
| 5A | Сушка | Dry | `DRY` | `C0` | `4A51C00A8C8838` | captured |
| 5B | Подсветка / массаж | Light / massage | `LIGHT` | `D0` | `4A51D00A8C8838` | captured |
| 6A | Нагрев сиденья | Seat heat | `HEAT_SEAT` | `90` | `4A51900E00C05F` | captured |
| 6B | Температура воды | Water temperature | `HEAT_WATER` | `10` | `4A51100280C05D` | captured |
| 7A | Температура воздуха | Air temperature | `HEAT_AIR` | `50` | `4A51500A80005D` | captured |
| 8A | Напор + | Pressure + | `PRESS_UP` | `04` | `4A51040ECCCC5A` | captured |
| 8B | Напор − | Pressure − | `PRESS_DOWN` | `84` | `4A51840ECCC43A` | captured |
| 9A | Сопло ближе | Nozzle closer | `NEARER` | `B0` | `4A51B00A8C8804` | captured |
| 9B | Сопло дальше | Nozzle farther | `FARTHER` | `70` | `4A51700A848844` | captured |
| 10A | Профиль 1 | Profile 1 | `USER1` | `24` | `4A51240ECCCC46` | inferred |
| 10B | Профиль 2 | Profile 2 | `USER2` | `A4` | `4A51A40ECCCC26` | inferred |

- **tested** — оба смыва проверены на устройстве в версии 0.1 / both flushes worked on the appliance with v0.1.
- **captured** — есть запись штатного пульта, отдельная проверка этой команды в полной версии не подтверждена / recorded from the original remote, individual replay in the full sketch unconfirmed.
- **inferred** — пакет записан, назначение определено по порядку нажатий / captured frame, label inferred from the press sequence.

## Кодирование / Encoding

### Lite 2.0 · CC1101 TX FIFO

**RU** — При кварце 26 МГц скорость составляет около 4004,48 бит/с. Каждый бит кодируется четырьмя тактами OOK, 0 → 1000, 1 → 1110. После 56 бит идёт один высокий такт и 27 низких. Два кадра по 252 такта занимают 63 байта. Буфер передаётся дважды без преамбулы, синхрослова, CRC и перемешивания. Настройка частоты 433,92 МГц сохраняет поправку FSCTRL0 = 35 из исходной библиотеки.

**EN** — At 26 MHz the rate is about 4004.48 bps. Encode 0 as 1000 and 1 as 1110 in OOK. Append one high tick and 27 low ticks after the 56 bits. Two 252-tick frames fit in 63 bytes. Send the buffer twice without preamble, sync word, CRC or whitening. The nominal 433.92 MHz setting retains the original FSCTRL0 = 35 correction.

### Lite 1.0 · Full

CC1101 · 433.92 MHz · asynchronous ASK/OOK · ESP32 RMT 1 MHz · 0 dBm setting.

| Элемент / Symbol | HIGH, µs | LOW, µs |
|---|---:|---:|
| 0 | 250 | 750 |
| 1 | 750 | 250 |
| Завершение / End | 250 | 6940 |

**RU** — Читаем HEX слева направо от бита 55 до бита 0. Например, первый байт `4A` даёт `01001010`. После 56 бит добавляем завершающий импульс с паузой. Одна посылка занимает 63,19 мс. Скетч передаёт её четыре раза за 252,76 мс. Это параметры рабочей реализации. Минимальное число повторов не исследовалось.

**EN** — Read the hex string left to right from bit 55 through bit 0. The first byte `4A` gives `01001010`. Append the end pulse and gap after 56 bits. One frame takes 63.19 ms. The sketch repeats it four times in 252.76 ms. The minimum repeat count is unknown.

## Поля пакета / Frame fields

Пример большого смыва / Full flush example — `4A 51 C4 0E CC C4 06`.

| Байт / Byte | Маска / Mask | Наблюдение | Observation |
|---|---|---|---|
| B1–B2 | — | Постоянный префикс 4A51 в этой выборке | Constant prefix in this sample |
| B3 | FF | Код действия | Action code |
| B4 | 0C | Температура воды | Water heat |
| B5 | C0 | Нагрев сиденья | Seat heat |
| B5 | 0C | Положение сопла | Nozzle position |
| B6 | C0 | Температура воздуха | Dryer heat |
| B6 | 0C | Напор воды | Water pressure |
| B7 | — | Назначение не установлено | Purpose unknown |

**RU** — Маски отражают изменения между записями. Соответствие значений физическим уровням и алгоритм последнего байта неизвестны. Например, для STOP записаны `4A51000ECCC45A` и `4A51000A8C8868`. В обоих B3 равен 00. Используйте цельный записанный пакет. Изменение B3 или отдельных полей вручную может привести к другой настройке или отсутствию реакции. Совместимость с другой ревизией пульта не проверена.

**EN** — Masks describe differences between captures. Physical levels and the rule for the last byte are unknown. STOP was recorded as both `4A51000ECCC45A` and `4A51000A8C8868`, each with B3 equal to 00. Use a complete captured frame. Editing individual bytes may change settings or produce an invalid command. Other remote revisions are untested.

## Пример / Example

Внутри скетча после успешного запуска радио / Inside the sketch after radio initialization

```cpp
// Отправка малого смыва с учётом паузы / Small flush with the cooldown check
sendAction(SMALL);
```

Получение длительностей из CSV без оборудования / Generate pulse durations offline from the CSV

```python
import csv

with open("commands.csv", encoding="utf-8") as file:
    row = next(r for r in csv.DictReader(file) if r["action"] == "SMALL")
bits = f"{int(row['frame_hex'], 16):056b}"
assert bits == row["msb_bits"]
pulses = [(750, 250) if b == "1" else (250, 750) for b in bits]
pulses.append((250, 6940))
assert sum(high + low for high, low in pulses) == 63190
print(pulses * 4)
```

В CSV импортируйте `msb_bits` как текст, чтобы сохранить начальные нули. / Import `msb_bits` as text to preserve leading zeros.
