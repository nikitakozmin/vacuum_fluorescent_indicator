#include <Arduino.h>

// Распределение пинов
const int segments[] = {2, 3, 4, 5, 6, 7, 8, 9};       // БИТЫ: [1:DP, 2:Низ, 3:ПрНиз, 4:ЛвНиз, 5:Центр, 6:ПрВерх, 7:ЛвВерх, 8:Верх]
const int grids[] = {10, 11, 12, 13, A0, A1, A2, A3, A4, A5}; // 10 сеток

#define NUM_GRIDS 10
#define NUM_SEGMENTS 8

// Буфер отображения
volatile byte displayBuffer[NUM_GRIDS];

// Временный буфер для сбора декодированных символов
byte textBuffer[NUM_GRIDS];
int textIndex = 0;
byte utf8_high_byte = 0;

// Маски (обратный порядок относительно распределения)
// Цифры
const byte fontNumbers[] = {
  0b11101110, // 0
  0b00100100, // 1
  0b10111010, // 2
  0b10110110, // 3
  0b01110100, // 4
  0b11010110, // 5
  0b11011110, // 6
  0b10100100, // 7
  0b11111110, // 8
  0b11110110  // 9
};

// Английский алфавит
const byte fontAlphaENG[] = {
  0b11111100, // A
  0b01011110, // b
  0b11001010, // C
  0b00111110, // d
  0b11011010, // E
  0b11011000, // F
  0b11110110, // G
  0b01111100, // H
  0b00100100, // I
  0b00100110, // J
  0b01111000, // K
  0b01001010, // L
  0b10001100, // M
  0b00011100, // n
  0b11101110, // O
  0b11111000, // P
  0b11110100, // q
  0b11001000, // r
  0b11010110, // S
  0b01011010, // t
  0b01101110, // U
  0b00001110, // v
  0b01100010, // W
  0b00110100, // X
  0b01110110, // Y
  0b10111010  // Z
};

// Русский алфавит
const byte fontAlphaRUS[] = {
  0b11111100, // А
  0b11011110, // Б
  0b11111110, // В
  0b11001000, // Г
  0b00111110, // Д
  0b11011010, // Е
  0b00011000, // Ж
  0b10110110, // З
  0b01101110, // И
  0b11101100, // Й
  0b01111000, // К
  0b01001010, // Л
  0b10001100, // M
  0b01111100, // Н
  0b11101110, // О
  0b11101100, // П
  0b11111000, // Р
  0b11001010, // С
  0b01011010, // Т
  0b01110110, // У
  0b11011000, // Ф
  0b00110100, // Х
  0b00100110, // Ц
  0b01110100, // Ч
  0b00011000, // Ш
  0b00011000, // Щ
  0b01101110, // Ъ
  0b01111100, // Ы
  0b01011110, // Ь
  0b11011010, // Э
  0b01100110, // Ю
  0b11110100  // Я
};

byte getCharMask(byte character, byte isRussian) {
  if (isRussian) {
    if (character >= 0 && character < 32) return fontAlphaRUS[character];
    return 0b00000000;
  }
  if (character == ' ') return 0b00000000;
  if (character >= '0' && character <= '9') return fontNumbers[character - '0'];
  if (character >= 'A' && character <= 'Z') return fontAlphaENG[character - 'A'];
  if (character >= 'a' && character <= 'z') return fontAlphaENG[character - 'a'];
  if (character == '-') return 0b00010000; 
  if (character == '_') return 0b00000010; 
  return 0b00000000;
}

void setup() {
  Serial.begin(9600);

  for (int i = 0; i < NUM_SEGMENTS; i++) {
    pinMode(segments[i], OUTPUT);
    digitalWrite(segments[i], LOW);
  }
  for (int i = 0; i < NUM_GRIDS; i++) {
    pinMode(grids[i], OUTPUT);
    digitalWrite(grids[i], LOW);
    displayBuffer[i] = 0b00000000;
  }

  // Настройка Таймера 2 (прерывания каждые ~2 мс)
  cli();
  TCCR2A = 0; TCCR2B = 0; TCNT2 = 0;
  OCR2A = 249;
  TCCR2A |= (1 << WGM21);
  TCCR2B |= (1 << CS22) | (1 << CS20);
  TIMSK2 |= (1 << OCIE2A);
  sei();
}

// Фоновое мультиплексирование в прерывании
ISR(TIMER2_COMPA_vect) {
  static byte currentGrid = 0;

  // Blanking: гасим текущую физическую сетку
  digitalWrite(grids[currentGrid], LOW); 

  currentGrid++;
  if (currentGrid >= NUM_GRIDS) currentGrid = 0;

  // РЕВЕРС: Отображаем буфер задом наперед
  byte mask = displayBuffer[(NUM_GRIDS - 1) - currentGrid];
  
  for (int seg = 0; seg < NUM_SEGMENTS; seg++) {
    if (mask & (1 << seg)) {
      digitalWrite(segments[seg], HIGH);
    } else {
      digitalWrite(segments[seg], LOW);
    }
  }

  digitalWrite(grids[currentGrid], HIGH);
}

void loop() {
  while (Serial.available() > 0) {
    byte c = Serial.read();

    if (c == '\n' || c == '\r') {
      if (textIndex > 0) {
        // Смещение вправо, чтобы строка заканчивалась строго на начальной (правой) сетке
        int offset = NUM_GRIDS - textIndex;

        cli();
        for (int i = 0; i < NUM_GRIDS; i++) {
          if (i < offset) {
            displayBuffer[i] = 0b00000000;
          } else {
            displayBuffer[i] = textBuffer[i - offset];
          }
        }
        sei();
        
        textIndex = 0;
        utf8_high_byte = 0;
      }
      continue;
    }

    // Точка/запятая зажигает первый бит (DP) без смещения сетки
    if ((c == '.' || c == ',') && textIndex > 0) {
      textBuffer[textIndex - 1] |= 0b00000001; 
      continue;
    }

    // Декодер UTF-8
    if (c == 0xD0 || c == 0xD1) {
      utf8_high_byte = c;
      continue;
    }

    byte mask = 0;
    if (utf8_high_byte == 0xD0) {
      if (c >= 0x90 && c <= 0xBF) {
        mask = getCharMask((c >= 0xB0) ? (c - 0xB0) : (c - 0x90), 1);
      } else if (c == 0x81) {
        mask = getCharMask(5, 1);
      }
      utf8_high_byte = 0;
    } 
    else if (utf8_high_byte == 0xD1) {
      if (c >= 0x80 && c <= 0x8F) {
        mask = getCharMask(c - 0x80 + 16, 1);
      } else if (c == 0x91) {
        mask = getCharMask(5, 1);
      }
      utf8_high_byte = 0;
    } 
    else {
      mask = getCharMask(c, 0);
    }

    if (textIndex < NUM_GRIDS) {
      textBuffer[textIndex] = mask;
      textIndex++;
    }
  }
}
