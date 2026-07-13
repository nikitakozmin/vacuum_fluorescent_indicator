#include <Arduino.h>

const int segments[] = {2, 3, 4, 5, 6, 7, 8, 9};
const int grids[] = {10, 11, 12, 13, A0, A1, A2, A3, A4, A5};

void setup() {
  // Сегменты
  for (int i = 0; i < 8; i++) {
    pinMode(segments[i], OUTPUT);
    digitalWrite(segments[i], HIGH);
  }

  // Сетки
  for (int i = 0; i < 10; i++) {
    pinMode(grids[i], OUTPUT);
    digitalWrite(grids[i], HIGH);
  }
}

void loop() {
}
