# Trail to Oregon for the Apple-1
#
#   make        Apple-1 binary (build/trail.bin) and WozMon paste file
#               (build/trail.woz.txt), loaded and run at $0280;
#               copies of both are kept in dist/
#   make host   native build for playing on this computer (build/trail-host)
#   make sim    6502 build for the cc65 sim65 simulator (build/trail.sim)

CL65   = cl65
CFLAGS = -O -Or -Cl
LOAD   = 0280
B      = build

SRC_A1  = src/crt0.s src/trail.c src/io_apple1.c src/io_echo.s
SRC_HOST = src/trail.c src/io_host.c

all: $(B)/trail.bin $(B)/trail.woz.txt
	mkdir -p dist
	cp $(B)/trail.bin $(B)/trail.woz.txt dist/

$(B):
	mkdir -p $(B)

$(B)/trail.bin: $(SRC_A1) src/io.h apple1.cfg | $(B)
	$(CL65) -t none $(CFLAGS) -C apple1.cfg -m $(B)/trail.map \
		--obj-path $(B) -o $@ $(SRC_A1) none.lib
	@echo "Apple-1 binary: $$(wc -c < $@) bytes at \$$$(LOAD)"

$(B)/trail.woz.txt: $(B)/trail.bin tools/bin2woz.js
	node tools/bin2woz.js $< $(LOAD) > $@

host: $(B)/trail-host
$(B)/trail-host: $(SRC_HOST) src/io.h | $(B)
	cc -std=c89 -Wall -Wextra -O2 -o $@ $(SRC_HOST)

sim: $(B)/trail.sim
$(B)/trail.sim: $(SRC_HOST) src/io.h | $(B)
	$(CL65) -t sim6502 $(CFLAGS) --obj-path $(B) -o $@ $(SRC_HOST)

clean:
	rm -rf $(B) src/*.o

.PHONY: all host sim clean
