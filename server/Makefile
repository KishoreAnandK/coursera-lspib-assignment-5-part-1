
override CROSS_COMPILE:=$(CROSS_COMPILE)gcc
CFLAGS:=-g -Wall
TARGET:=aesdsocket
SOURCE:=aesdsocket.c
OBJECT:=aesdsocket.o

.PHONY: all
all: $(TARGET)
	
$(TARGET): $(OBJECT) $(SOURCE)
	$(CROSS_COMPILE) $(CFLAGS) $(OBJECT) -o $(TARGET)

%.o: %.c
	$(CROSS_COMPILE) $(CFLAGS) -c $< -o $@

.PHONY: clean
clean:
	rm -f $(OBJECT) $(TARGET)

