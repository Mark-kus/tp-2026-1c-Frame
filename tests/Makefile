# Suite de verificación de los arreglos hechos sobre el TP.
#
#   make          compila y corre todo
#   make <nombre> corre uno solo (ej: make test_hotplug)
#   make clean
#
# Cada test linkea SOLO los .c del módulo que ejercita y stubea el resto, así que se
# corren sin levantar los 7 procesos ni abrir un socket. No reemplazan a las pruebas
# integrales de la cátedra: cubren la lógica de cada arreglo puntual.

RAIZ  := ..
INC   := -I$(RAIZ)/utils/src -I$(RAIZ)/cpu/src -I$(RAIZ)/kernel_scheduler/src -I$(RAIZ)/kernel_memory/src
LIBS  := -lcommons -lpthread
BASE  := gcc -g -o
ASAN  := -fsanitize=address

MMU        := $(RAIZ)/cpu/src/mmu.c
STICKS     := $(RAIZ)/kernel_memory/src/gestor_sticks.c
STRUCTS    := $(RAIZ)/utils/src/structs.c
ESTADOS    := $(RAIZ)/kernel_scheduler/src/estado_procesos.c

TESTS := test_mmu test_hotplug test_layout test_mutex test_estados test_cpu_lifetime test_stick_ip

.PHONY: all clean $(TESTS)

all: $(TESTS)
	@echo
	@echo "===================== RESUMEN ====================="
	@fallos=0; \
	for t in $(TESTS); do \
		out=$$(./bin/$$t 2>&1); \
		if [ $$? -eq 0 ]; then estado="OK  "; else estado="FALLA"; fallos=1; fi; \
		printf "  %-5s %-20s %s\n" "$$estado" "$$t" "$$(echo "$$out" | tail -1)"; \
	done; \
	echo; \
	if [ $$fallos -eq 0 ]; then echo "SUITE VERDE"; else echo "HAY FALLOS"; exit 1; fi

bin logs:
	@mkdir -p $@

# --- C2 + P1: la MMU busca el segmento por ID, no por posición ---------------
test_mmu: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(MMU) $(INC) $(LIBS)
	@./bin/$@

# --- C8: hot-plug de Memory Stick, sin SEG_FAULT falsos ----------------------
test_hotplug: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(MMU) $(INC) $(LIBS)
	@./bin/$@

# --- C8: round-trip del layout, serializador de KM <-> parser de la CPU ------
test_layout: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(MMU) $(STICKS) $(INC) $(LIBS)
	@./bin/$@

# --- C6: el proceso que termina suelta sus mutex y sale de las colas ---------
test_mutex: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(RAIZ)/kernel_scheduler/src/mutex.c $(INC) $(LIBS)
	@./bin/$@

# --- C4: la transición de estado es atómica ---------------------------------
# Sin ASan a propósito: es un test de carrera y ASan altera bastante el timing.
test_estados: bin logs
	@$(BASE) bin/$@ -O1 $@.c $(ESTADOS) $(STRUCTS) $(INC) $(LIBS)
	@./bin/$@

# --- C5: el contexto de CPU sobrevive al timer de quantum -------------------
test_cpu_lifetime: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(RAIZ)/kernel_scheduler/src/corto_plazo.c \
		$(ESTADOS) $(RAIZ)/kernel_scheduler/src/pausa.c $(STRUCTS) $(INC) $(LIBS)
	@./bin/$@

# --- C3: la IP del Memory Stick se copia antes del free ---------------------
test_stick_ip: bin logs
	@$(BASE) bin/$@ $(ASAN) $@.c $(RAIZ)/kernel_memory/src/atender_stick.c $(STICKS) $(INC) $(LIBS)
	@./bin/$@

clean:
	rm -rf bin logs
