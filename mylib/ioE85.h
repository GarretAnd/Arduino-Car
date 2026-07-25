#ifndef IOE85_H
#define IOE85_H

#include <stdint.h>

void tfp_printf(char *fmt, ...);
void readString(char myString[], uint8_t maxLength);
uint8_t getNumber(void);

#define printf tfp_printf

#endif
