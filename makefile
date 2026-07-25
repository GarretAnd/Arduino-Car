MCU      = atmega328p
F_CPU    = 16000000UL
CC       = avr-gcc
OBJCOPY  = avr-objcopy
CFLAGS   = -std=gnu99 -Os -Wall -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Imylib

LIB_SRC  = mylib/i2c.c mylib/USARTE85.c mylib/ioE85.c mylib/nrf24l01Plus.c \
           mylib/txlib.c mylib/rxlib.c mylib/motorlib.c mylib/SteeringLib.c \
           mylib/ultrasonic.c mylib/mazeLib.c

CAR_SRC        = carMain.c $(LIB_SRC)
CONTROLLER_SRC = controllerMain.c mylib/i2c.c mylib/USARTE85.c mylib/ioE85.c \
                 mylib/nrf24l01Plus.c mylib/txlib.c mylib/rxlib.c \
                 mylib/JoySticklib.c mylib/displayLib.c

all: car.hex controller.hex

car.elf: $(CAR_SRC)
	$(CC) $(CFLAGS) -o $@ $^

controller.elf: $(CONTROLLER_SRC)
	$(CC) $(CFLAGS) -o $@ $^

%.hex: %.elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

clean:
	rm -f *.elf *.hex

.PHONY: all clean
