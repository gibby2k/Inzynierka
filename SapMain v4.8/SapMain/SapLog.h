#ifndef SAPLOG_H
#define SAPLOG_H
// =====================================================================
//  Konsola zdalna (08.12)
//  Wszystko, co program wypisuje przez Serial.print / printf / println,
//  idzie jak dotad do portu USB ORAZ do bufora, z ktorego zadanie sieciowe
//  wysyla pelne linie na temat MQTT sap/out/konsola (strona /konsola panelu WWW).
//  Plik dolaczamy jako OSTATNI #include w plikach, ktore pisza na Serial:
//  od tego miejsca "Serial" w kodzie oznacza SapLog.
// =====================================================================
#include <Arduino.h>

class SapLogClass : public Print {
public:
  void begin(unsigned long baud) { Serial.begin(baud); }
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* buf, size_t n) override;
  using Print::write;
  // Dla zadania sieciowego: kopiuje do 'max' bajtow PELNYCH linii z bufora (0 = nic gotowego)
  size_t pobierz(char* out, size_t max);
};
extern SapLogClass SapLog;

#ifndef SAPLOG_IMPL
#define Serial SapLog
#endif
#endif
